# EnseaSH: a micro shell in C

ENSEA, 2nd year, Computer Science major, System Programming
Synthesis lab "Ensea in the Shell" (2 sessions of 4 h)
Authors: Romain MÉTRO and Clara LEIRAS

## Goal

Build a micro shell called `enseash` that runs commands and displays information about their
execution: exit code or signal, and execution time.

Rules followed (from the lab subject): code in English, no magic numbers, no `printf` (only
`write`, which does not mix well with buffered output), no `system`, string functions from
`string.h` limited to the `strn...` family, one file per question.

## Repository layout

Each of us writes their own version of the shell, in a separate folder, so that we never edit
the same file at the same time.

| Path | Content |
| --- | --- |
| `romain/enseash_qN.c` | Romain's version, one file per question (N = 1, 2, 3...) |
| `clara/enseah*.c` | Clara's version |
| `README.md` | This report |

## Build and run

```bash
gcc -Wall -Wextra -g romain/enseash_q7.c -o romain/enseash_q7
./romain/enseash_q7
```

All files compile without any warning with `-Wall -Wextra`.

## Progress

| Question | Feature | Status |
| --- | --- | --- |
| 1 | Welcome message and prompt | Done, tested |
| 2 | REPL: read, execute a simple command, prompt again | Done, tested |
| 3 | Exit with `exit` or Ctrl+D | Done |
| 4 | Exit code or signal of the last command in the prompt | Done, tested |
| 5 | Execution time with `clock_gettime` | Done, tested |
| 6 | Commands with arguments | Done, tested |
| 7 | Redirections `<` and `>` | Done |
| 8 | Pipe `\|` | To do |
| 9 | Background execution with `&` | To do |

## Question 1: welcome message and prompt

```
$ ./enseash
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash %
```

- Every message is a `#define` constant, displayed by a small helper, `write_string`, which
  calls `write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE))`.
- `STDOUT_FILENO` (= 1) is the file descriptor of the standard output.
- The prompt has no trailing `\n`, so that the user types the command on the same line.
  Unlike `printf`, `write` displays it immediately, without waiting for a newline.

## Question 2: REPL (read, execute, print)

```
enseash % date
jeudi 10 décembre 2026, 10:47:58 (UTC+0100)
enseash % pwd
/home/ensea/Enseah
enseash %
```

- `read_command` reads one line from the standard input (`STDIN_FILENO`) into a buffer
  provided by `main`. `read` does not add a final `'\0'`, so the trailing `'\n'` is replaced by
  `'\0'` to get a valid C string. One byte is always kept free for this `'\0'`.
- `execute_command` creates a child with `fork()`:
  - in the child (`fork` returns 0), `execlp(cmd, cmd, NULL)` replaces the program by the
    command, searched in the `PATH`;
  - if `execlp` returns, the command does not exist: the child prints `Command not found`
    and calls `exit(EXIT_FAILURE)`. Without this `exit`, the child would go back to the loop
    and two shells would read the keyboard;
  - the father waits for this child with `waitpid(pid, &status, 0)`, then prints the prompt
    again.
- An empty line prints the prompt again without creating any process.

## Question 3: exit with `exit` or Ctrl+D

```
enseash % exit
Bye bye...
$
```

- `exit` is not a program in `/bin`: it is a built-in command, because only the shell itself
  can decide to stop. A child running "exit" would only stop itself. It is therefore checked
  in the shell, before any `fork`.
- `is_exit_command` uses `strncmp(cmd, "exit", sizeof("exit"))`. `sizeof` counts the final
  `'\0'` (5 bytes), so `exitoto` is not taken for `exit`.
- Ctrl+D is detected when `read` returns 0 (end of file). A newline is written first, because
  the cursor is still after the prompt.
- Both cases leave the loop with `break`, and `Bye bye...` is written once, after the loop.

## Question 4: exit code or signal in the prompt

```
enseash % false
enseash [exit:1] % cat
enseash [sign:15] %
```

(`cat` was killed from another terminal with `pkill -x cat`.)

- `waitpid` stores in one `int` both how the child ended and the associated number. This value
  is decoded with macros: `WIFEXITED` / `WEXITSTATUS` for a normal end, `WIFSIGNALED` /
  `WTERMSIG` for a child killed by a signal.
- `execute_command` receives the address of `status`, so that `main` keeps the value until the
  next prompt.
- `has_status` tells whether a command has already run: the first prompt shows no code.
- `write` can only display bytes, so `snprintf` first builds the prompt in a buffer, with the
  number converted to text. It displays nothing itself.
- An unknown command gives `[exit:1]`, the `EXIT_FAILURE` returned by the child.

## Question 5: execution time

The prompt becomes `enseash [exit:0|Nms] %` (or `enseash [sign:15|Nms] %`), where N is the
duration of the last command in milliseconds.

- `clock_gettime(CLOCK_MONOTONIC, ...)` is called just before `fork` and just after `waitpid`.
  The measure therefore includes the creation of the child.
- `CLOCK_MONOTONIC` never goes back, whereas `CLOCK_REALTIME` follows the system date, which
  can be changed during the measure.
- `get_elapsed_ms` combines the seconds and the nanoseconds: `tv_nsec` restarts from 0 every
  second, so using it alone could give a negative duration.

## Question 6: commands with arguments

`parse_command` splits the line into words, and `execvp` runs the result. For `ls -l /tmp`:

```
argv[0] = "ls"   argv[1] = "-l"   argv[2] = "/tmp"   argv[3] = NULL
```

- `strtok` replaces each separator (space or tab) by `'\0'` directly in the line. The words are
  not copied: `argv` only stores the address of each of them.
- `execvp` replaces `execlp`, because the number of arguments is no longer known in advance. It
  takes an array, which must end with `NULL`.
- The line is now split before testing `exit`, so a line made of spaces is treated as an empty
  line, and `exit` followed by a space is accepted.
- Limit: quotes are not interpreted.

## Question 7: redirections with `<` and `>`

```
enseash % ls > filelist.txt
enseash [exit:0|1ms] % wc -l < filelist.txt
44
enseash [exit:0|4ms] %
```

(Example from the lab subject.)

- `redirect_to_file` opens the file, then `dup2(fd, target_fd)` makes the standard input (0) or
  output (1) refer to it. The original descriptor is then useless and is closed.
- `>` opens the file with `O_WRONLY | O_CREAT | O_TRUNC`: it is created if needed and emptied if
  it already exists. `<` uses `O_RDONLY`.
- `apply_redirections` removes the symbols and the file names from `argv`, so that the command
  only receives its real arguments.
- All this is done in the child, between `fork` and `execvp`: the father keeps its own input and
  output, and the descriptors are kept when the child becomes the command.
- Error messages are written on `STDERR_FILENO`, otherwise `unknown > file` would hide
  `Command not found` in the file.
- Limit: spaces are required around `<` and `>`.

## Difficulties met

- Working from a virtual machine: the VM had no network access (its adapter was attached to a
  VirtualBox NAT network whose service was not running). Switching the adapter to plain NAT and
  setting the gateway (`10.0.2.2`) and DNS (`10.0.2.3`) fixed it.
- Pushing at the same time from two computers: `git push` is rejected when the other person
  pushed first, solved with `git pull --rebase` before each push. Working in separate files
  avoids merge conflicts.

## Use of AI

We used Claude, an AI assistant by Anthropic, during this lab:

- to prepare the sessions (review of the course notions, guide for each question);
- to get guidelines and ideas on how to develop and structure the code;
- to explain in detail the points we had not fully understood (file descriptors, output
  parameters, decoding of the status, splitting of the command line...), in order to deepen
  our understanding and learn from the lab;
- to help with the layout of this README.
