# Mini Shell in C

A simple Linux mini-shell implemented in C for an Operating Systems lab.

## Features

- Executes normal Linux commands using `fork()` and `execvp()`
- Supports input redirection using `<`
- Supports output redirection using `>`
- Supports one pipe using `|`
- Supports background execution using `&`
- Includes built-in `cd`
- Includes built-in `exit`

## Files

```text
mini-shell-c-github/
├── mini_shell.c
├── Makefile
├── README.md
├── .gitignore
└── docs/
    └── OS-Lab3-2.pdf
```

## Build

```bash
make
```

## Run

```bash
./mini_shell
```

## Example Commands

```bash
ls
pwd
cd ..
cat input.txt
cat < input.txt
echo hello > output.txt
cat input.txt | grep hello
sleep 5 &
exit
```

## Notes

This program is designed for Linux/Unix-like systems because it uses POSIX system calls such as `fork`, `execvp`, `pipe`, `dup2`, and `waitpid`.
