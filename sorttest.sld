use "std/io";
use "std/sort";
export func main() -> int {
    let xs = [42, 7, 19, 3];
    sort(xs);
    for v in xs { print_int(v); print(" "); }
    $println("");
    print_int(sum(xs));
    $println("");
    return 0;
}
