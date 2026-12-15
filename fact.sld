func fact(n: int) -> int {
    if n <= 1 { return 1; }
    return n * fact(n - 1);
}
export func main() -> int {
    for i in 1..8 {
        print_int(fact(i));
        $print(" ");
    }
    $println("");
    return 0;
}
