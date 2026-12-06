"""AuroraOS application creation, compilation and execution support."""
import os
import shlex
import shutil
import subprocess
from pathlib import Path

APPS = Path("/AR/apps")
CACHE = Path("/AR/cache/bin")
EXTENSIONS = (".py", ".c", ".cpp", ".rs", ".asm", "")

TEMPLATES = {
    "py": '''#!/usr/bin/python3
import sys
print("Hello from AuroraOS Python!")
print("Arguments:", sys.argv[1:])
''',
    "c": '''#include <stdio.h>
int main(int argc, char **argv) {
    printf("Hello from AuroraOS C!\\n");
    for (int i = 1; i < argc; ++i) printf("arg[%d] = %s\\n", i, argv[i]);
    return 0;
}
''',
    "cpp": '''#include <iostream>
#include <string_view>
int main(int argc, char **argv) {
    std::cout << "Hello from AuroraOS C++20!\\n";
    for (int i = 1; i < argc; ++i) std::cout << "arg: " << std::string_view(argv[i]) << '\\n';
    return 0;
}
''',
    "rs": '''fn main() {
    println!("Hello from AuroraOS Rust!");
    for arg in std::env::args().skip(1) { println!("arg: {arg}"); }
}
''',
    "asm": '''; x86-64 Linux NASM example: no libc required
section .data
message db "Hello from AuroraOS x86-64 assembly!", 10
length equ $ - message
section .text
global _start
_start:
    mov rax, 1
    mov rdi, 1
    mov rsi, message
    mov rdx, length
    syscall
    mov rax, 60
    xor rdi, rdi
    syscall
''',
}


def resolve(name):
    supplied = Path(name)
    candidates = []
    if supplied.is_absolute() or supplied.parent != Path("."):
        candidates.append(supplied)
    else:
        candidates.extend((Path.cwd() / name, APPS / name))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
        if not candidate.suffix:
            for extension in EXTENSIONS[:-1]:
                if candidate.with_suffix(extension).is_file():
                    return candidate.with_suffix(extension)
    executable = shutil.which(name)
    if executable:
        return Path(executable)
    raise FileNotFoundError(f"application '{name}' was not found in cwd, /AR/apps, or PATH")


def invoke(command):
    print("\033[1;36m[ root run ]\033[0m", " ".join(shlex.quote(str(part)) for part in command))
    return subprocess.run([str(part) for part in command]).returncode


def run_program(name, arguments, cfg):
    source = resolve(name)
    suffix = source.suffix.lower()
    CACHE.mkdir(parents=True, exist_ok=True)
    if suffix == ".py":
        command = ["/usr/bin/python3", source, *arguments]
    elif suffix in (".c", ".cpp"):
        compiler = "/usr/bin/gcc" if suffix == ".c" else "/usr/bin/g++"
        flags = cfg.get("c_flags" if suffix == ".c" else "cpp_flags", "-O2")
        binary = CACHE / f"{source.stem}-{suffix[1:]}"
        if not binary.exists() or binary.stat().st_mtime < source.stat().st_mtime:
            result = invoke([compiler, *shlex.split(flags), source, "-o", binary])
            if result:
                return result
        command = [binary, *arguments]
    elif suffix == ".rs":
        binary = CACHE / f"{source.stem}-rust"
        if not binary.exists() or binary.stat().st_mtime < source.stat().st_mtime:
            result = invoke(["/usr/bin/rustc", "-C", f"opt-level={cfg.get('rust_opt', '2')}", source, "-o", binary])
            if result:
                return result
        command = [binary, *arguments]
    elif suffix in (".asm", ".s"):
        binary = CACHE / f"{source.stem}-asm"
        obj = CACHE / f"{source.stem}.o"
        if not binary.exists() or binary.stat().st_mtime < source.stat().st_mtime:
            result = invoke(["/usr/bin/nasm", "-f", "elf64", source, "-o", obj])
            if result:
                return result
            result = invoke(["/usr/bin/ld", "-o", binary, obj])
            if result:
                return result
        command = [binary, *arguments]
    else:
        if not os.access(source, os.X_OK):
            print(f"root: {source} is not executable", flush=True)
            return 126
        command = [source, *arguments]
    return invoke(command)


def new_program(language, name):
    language = language.lower().lstrip(".")
    aliases = {"python": "py", "c++": "cpp", "cxx": "cpp", "rust": "rs", "assembly": "asm", "nasm": "asm"}
    language = aliases.get(language, language)
    if language not in TEMPLATES:
        print("root: language must be py, c, cpp, rs, or asm")
        return 2
    target = Path(name)
    if not target.is_absolute() and target.parent == Path("."):
        target = APPS / name
    if not target.suffix:
        target = target.with_suffix("." + language)
    if target.exists():
        print(f"root: refusing to overwrite {target}")
        return 1
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(TEMPLATES[language])
    if language == "py":
        target.chmod(0o755)
    print(f"Created {target}\nRun: root run {target}")
    return 0


def main(arguments, cfg):
    if not arguments:
        print("root run NAME [ARGS...]       run or compile an application")
        print("root new LANG NAME           create py/c/cpp/rs/asm source")
        print("root edit NAME               edit an application")
        print("root list                    list /AR/apps")
        print("root clean                   remove cached compiled binaries")
        return 0
    action = arguments[0].lower()
    try:
        if action == "run" and len(arguments) >= 2:
            return run_program(arguments[1], arguments[2:], cfg)
        if action == "new" and len(arguments) >= 3:
            return new_program(arguments[1], arguments[2])
        if action == "edit" and len(arguments) >= 2:
            source = resolve(arguments[1])
            return subprocess.run([cfg.get("editor", "/usr/bin/nano"), str(source)]).returncode
        if action == "list":
            for path in sorted(APPS.glob("*")):
                if path.is_file():
                    print(f"{path.name:<28} {path.stat().st_size:>8} bytes")
            return 0
        if action == "clean":
            shutil.rmtree(CACHE, ignore_errors=True)
            CACHE.mkdir(parents=True, exist_ok=True)
            print("Compiled application cache cleared.")
            return 0
    except (OSError, subprocess.SubprocessError) as error:
        print(f"root: {error}")
        return 1
    print("root: invalid syntax; type root for help")
    return 2
