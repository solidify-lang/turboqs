use "std/io";
export func main() -> int {
    let x = 7;
    print_int(x * 8);
    $println("");
    print_int(3 * x + 10 * 2);
    $println("");
    print_int(x << 2);
    $println("");
    print_int(100 >> 3);
    $println("");
    print_int(2 + 3 * 4);
    $println("");
    print_int(x + 0);
    $println("");
    print_int(0 + x);
    $println("");
    print_int(x * 1);
    $println("");
    print_int(40 & 12);
    $println("");
    print_int(x & 5);
    $println("");
    return 0;
}
