// The checker streams through a single caller-owned context on each platform.
const Sha256 = @import("std").crypto.hash.sha2.Sha256;
comptime {
    if (@sizeOf(Sha256) > 256 or @alignOf(Sha256) > 16) @compileError("Adjust the native context");
}
export fn kit_begin(ctx: *Sha256) void {
    ctx.* = Sha256.init(.{});
}
export fn kit_update(ctx: *Sha256, data: [*]const u8, len: usize) void {
    ctx.update(data[0..len]);
}
export fn kit_end(ctx: *Sha256, digest: *[32]u8) void {
    ctx.final(digest);
}
