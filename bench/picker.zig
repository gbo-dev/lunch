extern fn open_menu() void;
extern fn next_key() c_int;
extern fn present() void;
extern fn line(c_int, [*]const u8, c_int, c_int) void;
extern fn read(c_int, [*]u8, usize) isize;
extern fn write(c_int, [*]const u8, usize) isize;

fn matches(row: []const u8, query: []const u8) bool {
    var i: usize = 0;
    while (i + query.len <= row.len) : (i += 1) {
        var j: usize = 0;
        while (j < query.len and row[i + j] | 32 == query[j] | 32) : (j += 1) {}
        if (j == query.len) return true;
    }
    return false;
}

pub fn main() u8 {
    var data: [1 << 20]u8 = undefined;
    var n: usize = 0;
    while (true) {
        const count = read(0, data[n..].ptr, data.len - n);
        if (count < 0) return 2;
        if (count == 0) break;
        n += @intCast(count);
        if (n == data.len) return 2;
    }
    var rows: [10000][]const u8 = undefined;
    var total: usize = 0;
    var start: usize = 0;
    for (data[0..n], 0..) |c, i| {
        if (c == 10) {
            if (total == rows.len) return 2;
            rows[total] = data[start..i];
            total += 1;
            start = i + 1;
        }
    }
    if (start != n) return 2;
    var query: [64]u8 = undefined;
    var len: usize = 0;
    var hits: [10000]usize = undefined;
    var count: usize = 0;
    open_menu();
    var pos: usize = 0;
    var dirty = true;
    while (true) {
        if (dirty) {
            count = 0;
            for (rows[0..total], 0..) |row, i| {
                if (matches(row, query[0..len])) {
                    hits[count] = i;
                    count += 1;
                }
            }
            pos = 0;
            dirty = false;
        }
        line(0, &query, @intCast(len), 0);
        const first = pos -| 7;
        for (hits[first..@min(first + 8, count)], 0..) |id, i| {
            const row = rows[id];
            line(@intCast(i + 1), row.ptr, @intCast(row.len), @intFromBool(first + i == pos));
        }
        present();
        switch (next_key()) {
            0xff1b => return 1,
            0xff0d => if (count > 0) {
                const row = rows[hits[pos]];
                if (write(1, row.ptr, row.len + 1) < 0) return 2;
                return 0;
            },
            0xff52 => {
                pos -|= 1;
            },
            0xff54 => if (pos + 1 < count) {
                pos += 1;
            },
            0xff08 => if (len > 0) {
                len -= 1;
                dirty = true;
            },
            32...126 => |key| if (len < query.len) {
                query[len] = @intCast(key);
                len += 1;
                dirty = true;
            },
            else => {},
        }
    }
}
