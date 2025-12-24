import os
import urllib.request

LIBS_DIR = "libs"
UNICORN_DIR = os.path.join(LIBS_DIR, "unicorn")
INCLUDE_DIR = os.path.join(UNICORN_DIR, "include", "unicorn")

BASE_URL = "https://raw.githubusercontent.com/unicorn-engine/unicorn/2.1.1/include/unicorn/"

HEADERS = [
    "unicorn.h",
    "platform.h",
    "m68k.h",
    "x86.h",
    "arm.h",
    "arm64.h",
    "mips.h",
    "ppc.h",
    "sparc.h",
    "tricore.h",
    "riscv.h",
    "s390x.h"
]

def download_file(url, dest):
    print(f"Downloading {url} to {dest}...")
    try:
        urllib.request.urlretrieve(url, dest)
        print(f"Downloaded successfully.")
    except Exception as e:
        print(f"Error downloading {url}: {e}")
        return False
    return True

def main():
    if not os.path.exists(INCLUDE_DIR):
        os.makedirs(INCLUDE_DIR)

    for header in HEADERS:
        url = BASE_URL + header
        dest = os.path.join(INCLUDE_DIR, header)
        download_file(url, dest)

    print("Headers setup complete.")

if __name__ == "__main__":
    main()
