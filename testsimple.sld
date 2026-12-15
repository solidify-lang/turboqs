func fib(n: int) -> int {
    if n < 2 { return n; }
    return fib(n - 1) + fib(n - 2);
}
export func main() -> int {
    let a = fib(10);
    print_int(a);
    $println("");
    return a;
}
