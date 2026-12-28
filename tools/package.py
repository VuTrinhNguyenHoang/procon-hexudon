"""Create the standalone ORBIT source distribution from tracked files."""
import argparse
from pathlib import Path
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
README = """# ORBIT

ORBIT là solver cho HEXUDON do đội IUH Brainiac phát triển.

## Biên dịch và kiểm tra

Dùng Linux hoặc Ubuntu trên WSL với Python 3.10 trở lên, GNU Make và g++ hỗ trợ C++20.
Trong thư mục ORBIT, chạy

```bash
make
make test
python3 live.py --help
```

## Kết nối máy chủ

Đặt biến môi trường `BTC_URL` thành địa chỉ máy chủ. Nhập token khi được nhắc.

```bash
read -rsp 'Token: ' PROCON_TOKEN
PROCON_TOKEN="$PROCON_TOKEN" python3 live.py --url "$BTC_URL" --out runs/match-01
unset PROCON_TOKEN
```

Client dùng `build/orbit` với cấu hình `configs/MA.json`. Dùng một thư mục kết quả mới cho mỗi trận.
Xem [đặc tả API](btc/openapi.json) và [ghi công](btc/CREDITS.txt).
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    paths = subprocess.check_output(
        ['git', 'ls-files', '-z', '--', 'src', 'include', 'tests',
         'btc', 'configs/MA.json', 'live.py', 'Makefile'], cwd=ROOT
    ).decode().split('\0')
    with ZipFile(args.output, 'x', compression=ZIP_DEFLATED, compresslevel=9) as out:
        out.writestr('ORBIT/README.md', README)
        for name in filter(None, paths):
            data = (ROOT / name).read_bytes()
            if name == 'Makefile':
                # Replay verification needs Horizon and the benchmark dataset.
                data = data.replace(b'\tpython3 -B benchmark/final.py verify\n', b'')
                if b'benchmark/' in data:
                    raise ValueError('Check standalone test dependencies')
            out.writestr('ORBIT/' + name, data)


if __name__ == '__main__':
    main()
