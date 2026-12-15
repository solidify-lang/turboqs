func fib(n: int) -> int {
    if n < 2 { return n; }
    return fib(n - 1) + fib(n - 2);
}
export func main() -> int {
    for i in 0..10 {
        print_int(fib(i));
        $print(" ");
    }
    $println("");
    return 0;
}
