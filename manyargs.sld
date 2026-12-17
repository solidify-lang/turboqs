use "std/io";
func add6(a: int, b: int, c: int, d: int, e: int, f: int) -> int {
    return a + b + c + d + e + f;
}
export func main() -> int {
    print_int(add6(1, 2, 3, 4, 5, 6));
    $println("");
    let xs = [5, 4, 3, 2, 1];
    for i, v in xs { print_int(i); print("="); print_int(v); print(" "); }
    $println("");
    print_int(xs[1..3].len);
    $println("");
    return 0;
}
