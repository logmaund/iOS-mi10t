// Standalone EFI data rehearsal. No partition I/O, MMIO or kernel jump.
const std = @import("std");
const efi = std.os.uefi;
const ram = @import("ram.zig");
const BS = efi.tables.BootServices;
extern fn get_video(input: *const [6]u64, out: *[6]u64) c_int;
extern fn stage04(buf: *[16384]u8, base: u64, video: *const [6]u64, write: c_int) c_int;
fn put(s: []const u8) void {
    const out = efi.system_table.con_out orelse return;
    var wide: [128]u16 = undefined;
    for (s, 0..) |c, i| wide[i] = c;
    wide[s.len] = 0;
    _ = out.outputString(wide[0..s.len :0].ptr) catch return;
}
fn hex(x: u64) void {
    var buf: [16]u8 = undefined;
    for (0..16) |i| buf[15 - i] = "0123456789abcdef"[@as(u4, @truncate(x >> @intCast(i * 4)))];
    put(&buf);
}
fn prepare(bs: *BS, base: u64, screen: *const [6]u64) !void {
    if (!ram.verify(bs, base, .loader_data)) return error.Unconfirmed;
    // Skip 8 MiB to represent an image span. No executable code is loaded.
    const buf: *[16384]u8 = @ptrFromInt(base + 0x800000);
    defer @memset(@as(*volatile [16384]u8, buf), 0);
    if (stage04(buf, base, screen, 1) != 0) return error.StageFailed;
    put("Staged at 0x");
    hex(@intFromPtr(buf));
    put("\r\n");
    try bs.stall(3_000_000);
    if (stage04(buf, base, screen, 0) != 0) return error.ReadbackFailed;
}
fn trial(bs: *BS) !void {
    const gop = (try bs.locateProtocol(efi.protocol.GraphicsOutput, null)) orelse return error.NoGop;
    const m = gop.mode;
    const i = m.info;
    if (m.size_of_info < @sizeOf(@TypeOf(i.*))) return error.BadGop;
    const input = [6]u64{ m.frame_buffer_base, m.frame_buffer_size, i.horizontal_resolution, i.vertical_resolution, i.pixels_per_scan_line, @backingInt(i.pixel_format) };
    var video: [6]u64 = undefined;
    if (get_video(&input, &video) != 0) return error.BadVideo;
    const base = (try ram.choose(try ram.snapshot(bs))).base;
    if (base < input[0] + input[1] and input[0] < base + ram.wanted) return error.FramebufferOverlap;
    const pages = try bs.allocatePages(.{ .address = @ptrFromInt(base) }, .loader_data, ram.wanted / 4096);
    const result = if (@intFromPtr(pages.ptr) == base) prepare(bs, base, &video) else error.WrongAddress;
    bs.freePages(pages) catch return error.ReleaseFailed;
    if (!ram.verify(bs, base, .conventional_memory)) return error.ReleaseUnconfirmed;
    try result;
}
pub fn main() efi.Status {
    const bs = efi.system_table.boot_services orelse return .unsupported;
    if (efi.system_table.con_out == null) return .unsupported;
    put("RAZER UNIXNU TEST 04  /  NO KERNEL\r\n");
    put("DarwinBoot args 1152  /  256 MiB\r\n");
    const result = trial(bs);
    if (result) |_| {
        put("PASS 04  Args, GOP, tree and RAM release\r\n");
    } else |err| {
        put("STOP  ");
        put(@errorName(err));
        put("\r\n");
    }
    put("Returning in 20 seconds.\r\n");
    bs.stall(20_000_000) catch return .device_error;
    put("Returning to firmware.\r\n");
    if (result) |_| return .success else |_| return .aborted;
}
