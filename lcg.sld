use "std/io";
export func main() -> int {
    let mut x = 1;
    let mut s = 0;
    for i in 0..2000000 {
        x = ($mul_wrap(x, 1664525) + 1013904223) & 4294967295;
        s += x & 1;
    }
    print_int(s);
    $println("");
    return 0;
}
