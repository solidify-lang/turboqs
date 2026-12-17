use "std/io";
use "std/math";
use "std/str";

export func main() -> int {
    print("gcd=");
    print_int(gcd(84, 36));
    $println("");
    print_int(parse_int("-42") + str_len("solidify"));
    $println("");
    let mut n = 0;
    do { n += 1; } while n < 5;
    print_int(n);
    $println("");
    for i in 0..10 {
        if i == 3 { continue; }
        if i == 6 { break; }
        print_int(i);
    }
    $println("");
    return 0;
}
