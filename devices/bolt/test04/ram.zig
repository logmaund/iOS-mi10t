// ARM64 EFI loader rehearsal. Map checks for the temporary Test 04 data window.
const std = @import("std");
const efi = std.os.uefi;
const mib: u64 = 1024 * 1024;
const boundary = 2 * mib;
pub const wanted = 256 * mib;
const page = @sizeOf(efi.Page);
const Map = efi.tables.MemoryMapSlice;
const BS = efi.tables.BootServices;
var buffer: [256 * 1024]u8 align(8) = undefined;

const Window = struct { base: u64, size: u64 };
fn limit(start: u64, count: u64) ?u64 {
    const bytes = std.math.mul(u64, count, page) catch return null;
    return std.math.add(u64, start, bytes) catch null;
}
fn aligned(start: u64, count: u64) ?Window {
    const mask = ~(boundary - 1);
    const end = (limit(start, count) orelse return null) & mask;
    const lo = (std.math.add(u64, @max(start, page), boundary - 1) catch return null) & mask;
    if (end -| lo < wanted) return null;
    return .{ .base = lo, .size = end - lo };
}
pub fn snapshot(bs: *BS) !Map {
    const m = try bs.getMemoryMap(&buffer);
    if (m.info.descriptor_size < @sizeOf(efi.tables.MemoryDescriptor) or m.info.descriptor_size % 8 != 0)
        return error.BadDescriptor;
    return m;
}
pub fn choose(m: Map) !Window {
    var best = Window{ .base = 0, .size = 0 };
    var it = m.iterator();
    while (it.next()) |d| {
        if (d.type != .conventional_memory) continue;
        const w = aligned(d.physical_start, d.number_of_pages) orelse continue;
        if (w.size > best.size) best = w;
    }
    if (best.size == 0) return error.NoAlignedWindow;
    return best;
}
fn covers(m: Map, base: u64, kind: efi.tables.MemoryType) bool {
    const end = std.math.add(u64, base, wanted) catch return false;
    var it = m.iterator();
    while (it.next()) |d| {
        if (d.type != kind or d.physical_start > base) continue;
        if ((limit(d.physical_start, d.number_of_pages) orelse continue) >= end) return true;
    }
    return false;
}
pub fn verify(bs: *BS, base: u64, kind: efi.tables.MemoryType) bool {
    return covers(snapshot(bs) catch return false, base, kind);
}
