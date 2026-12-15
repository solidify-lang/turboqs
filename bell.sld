export func main() -> int {
    let q = $qalloc(2);
    $h(q);
    $cnot(q, q + 1);
    let a = $measure(q);
    let b = $measure(q + 1);
    $print("Bell: ");
    $print(a + 48 as u8);
    $print(b + 48 as u8);
    $println("");
    return 0;
}
