type Token = enum {
    Eof,
    Number(value: int),
};
export func main() -> int {
    let t = Number("nope");
    match t {
        Eof => { return 0; },
        Number(n) => { return n; },
        otherwise => { return -1; },
    }
}
