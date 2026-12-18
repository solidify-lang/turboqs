use "std/io";
export func main() -> int {
    let t = true;
    let f = false;
    if not (t and f or not f) { print("logic-bad"); return 1; }
    let x = (1 << 5) | 10;
    let y = ~0;
    if x != 42 or y != -1 or (y & x) != x { print("bitwise-bad"); return 1; }
    let a = 'A';
    if a != 65 or '\n' != 10 or '\\' != 92 or '\x41' != 65 { print("char-bad"); return 1; }
    if 0x601 != 1537 or 0X10 != 16 or 0xff != 255 { print("hex-bad"); return 1; }
    let mut i = 0;
    loop {
        i += 1;
        if i == 42 { break; }
    }
    if i != 42 { print("loop-bad"); return 1; }
    let mut c = 0;
    loop {
        c += 1;
        if c > 100 { break; }
        if c != 7 { continue; }
        print_int(c);
        $println("");
    }
    let base = [10, 20];
    let xs = $push(base, 30);
    let xs2 = $push(xs, 40);
    if base.len != 2 or xs.len != 3 or xs2.len != 4 { print("push-len-bad"); return 1; }
    if base[0] != 10 or xs[1] != 20 or xs2[3] != 40 { print("push-val-bad"); return 1; }
    print_int($push(base, 99).len);
    $println("");
    return 0;
}
