export func main() -> int {
    for i in 1..6 {
        print_int(i);
        $print(":");
        print_int(i % 3);
        $println("");
    }
    return 0;
}
