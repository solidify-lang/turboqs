use "std/io";
export func main() -> int {
    let xs = [10, 20, 30];
    print_int(xs[0] + xs[2]);
    $println("");
    xs[1] = 99;
    print_int(xs[1]);
    $println("");
    print_int(xs.len);
    $println("");
    let ys = xs[1..3];
    print_int(ys[0] + ys[1]);
    $println("");
    xs[1] += 1;
    print_int(xs[1]);
    $println("");
    for v in xs { print_int(v); print(" "); }
    $println("");
    let s = "hello";
    print_int(s[1]);
    $println("");
    let t = "ab" + "cd";
    print_int($len(t));
    $println("");
    return 0;
}
