// EFI display rehearsal, using only the firmware graphics API. No direct framebuffer writes.
const std = @import("std");
const efi = std.os.uefi;
const BS = efi.tables.BootServices;
const GOP = efi.protocol.GraphicsOutput;
const Pixel = GOP.BltPixel;
extern fn advance(step: c_uint) c_int;
extern fn draw(step: c_uint, src: [*]u64, dst: [*]u32, w: c_uint, h: c_uint, pitch: c_uint, stride: c_uint) c_int;

const w = 480;
const h = 112;
const pitch = w + 8;
var source: [pitch * h]u64 = undefined;
var frame: [w * h]u32 = undefined;
var saved: [w * h]Pixel = undefined;
var readback: [w * h]Pixel = undefined;
fn put(s: []const u8) void {
    const out = efi.system_table.con_out orelse return;
    var wide: [128]u16 = undefined;
    if (s.len >= wide.len) return;
    for (s, 0..) |c, i| wide[i] = c;
    wide[s.len] = 0;
    _ = out.outputString(wide[0..s.len :0].ptr) catch return;
}
fn verifyPixels(buf: *const [w * h]Pixel, step: usize) bool {
    for (buf, 0..) |p, k| {
        const x = k % w;
        const y = k / w;
        const active = y >= h / 8 and y < h - h / 8 and x < (w / 5) * step and x % (w / 5) >= w / 80 and x % (w / 5) < w / 5 - w / 80;
        const green: u8 = if (active) 255 else 0;
        if (p.red != 0 or p.green != green or p.blue != (if (step == 5) @as(u8, 0) else green)) return false;
    }
    return true;
}
fn sequence(bs: *BS, gop: *GOP, x: usize, y: usize) !void {
    for (1..6) |step| {
        if (advance(@intCast(step)) != 1) return error.QueuePolicy;
        if (draw(@intCast(step), &source, &frame, w, h, pitch, w) != 1) return error.Convert;
        const pixels: *[w * h]Pixel = @ptrCast(&frame);
        if (!verifyPixels(pixels, step)) return error.Raster;
        try gop.blt(pixels, .blt_buffer_to_video, 0, 0, x, y, w, h, w * 4);
        try bs.stall(100_000);
        @memset(&readback, .{ .red = 1, .green = 1, .blue = 1, .reserved = 0 });
        try gop.blt(&readback, .blt_video_to_blt_buffer, x, y, 0, 0, w, h, w * 4);
        if (!verifyPixels(&readback, step)) return error.StalePixels;
        try bs.stall(1_100_000);
    }
}
fn trial(bs: *BS) !void {
    const gop = (try bs.locateProtocol(GOP, null)) orelse return error.NoGop;
    const m = gop.mode;
    if (m.size_of_info < @sizeOf(@TypeOf(m.info.*))) return error.BadMode;
    const width = m.info.horizontal_resolution;
    const height = m.info.vertical_resolution;
    if (width < w or height < h + 80) return error.ScreenSmall;
    const x = (width - w) / 2;
    const y = (height - h) / 2;
    try gop.blt(&saved, .blt_video_to_blt_buffer, x, y, 0, 0, w, h, w * 4);
    const result = sequence(bs, gop, x, y);
    gop.blt(&saved, .blt_buffer_to_video, 0, 0, x, y, w, h, w * 4) catch return error.Restore;
    try result;
}
// Read a named status card on the source volume. The board can log this read.
// Missing files or caching must never turn an inconclusive observation into PASS.
fn card(bs: *BS, comptime name: []const u8) !void {
    const img = (try bs.handleProtocol(efi.protocol.LoadedImage, efi.handle)) orelse return error.NoImage;
    const fs = (try bs.handleProtocol(efi.protocol.SimpleFileSystem, img.device_handle orelse return error.NoDevice)) orelse return error.NoVolume;
    const root = try fs.openVolume();
    defer root.close() catch {};
    const f = try root.open(std.unicode.utf8ToUtf16LeStringLiteral(name), .read, .{});
    defer f.close() catch {};
    var b: [512]u8 = undefined;
    if (try f.read(&b) != 512 or !std.mem.startsWith(u8, &b, name)) return error.NoCard;
}
pub fn main() efi.Status {
    const bs = efi.system_table.boot_services orelse return .unsupported;
    if (efi.system_table.con_out == null) return .unsupported;
    put("RAZER DISPLAY 05 / Simulated GPU failures\r\n");
    put("Watch for 1 to 5 bars, ending green.\r\n");
    const result = trial(bs);
    if (result) |_| {
        put("PASS 05  Five frames read back\r\n");
        card(bs, "PASS05.TXT") catch put("Status card unavailable\r\n");
    } else |err| {
        put("STOP  ");
        put(@errorName(err));
        put("\r\n");
        card(bs, "STOP05.TXT") catch put("Status card unavailable\r\n");
    }
    put("Returning in 15 seconds.\r\n");
    bs.stall(15_000_000) catch return .device_error;
    put("Returning to firmware.\r\n");
    if (result) |_| return .success else |_| return .aborted;
}
