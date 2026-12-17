export func main() -> int {
    let mut v = 5;
    let pv = &v;
    *pv = "no";
    return v;
}
