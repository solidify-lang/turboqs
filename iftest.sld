export func main() -> int {
    for i in 1..6 {
        if i % 3 == 0 {
            $println("Fizz");
        } else {
            print_int(i);
            $println("");
        }
    }
    return 0;
}
