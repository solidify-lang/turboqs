#!/data/data/com.termux/files/usr/bin/bash
set -e
cc -O2 -w -o pevm pevm.c
./pevm hello2.sld -o hello2.exe
file hello2.exe
python3 - <<'PY'
import pefile
p = pefile.PE('hello2.exe')
assert p.OPTIONAL_HEADER.Magic == 0x20b
assert p.OPTIONAL_HEADER.Subsystem == 3
assert [s.Name.decode().rstrip('\0') for s in p.sections] == ['.text', '.rdata', '.data']
names = [i.name.decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports]
assert names == ['ExitProcess', 'GetStdHandle', 'WriteFile', 'lstrlenA'], names
print('PE validation OK:', hex(p.OPTIONAL_HEADER.AddressOfEntryPoint), names)
PY
