type Token = enum {
    Eof,
    Number(value: int),
};
export func main() -> int {
    let t = Eof;
    match t {
        Missing => { return 1; },
        Eof => { return 0; },
        otherwise => { return -1; },
    }
}
