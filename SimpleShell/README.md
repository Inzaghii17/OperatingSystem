# SimpleShell: A Unix Shell in C

This project is a custom Unix shell implemented in the C programming language.  
It serves as a command-line interface that can parse user input, execute external commands, handle complex pipelines, and maintain a detailed history of commands executed during a session.

---

## ✨ Features

- **Command Execution**: Executes any standard Unix command (e.g., `ls`, `wc`, `grep`) along with its arguments.
- **Pipes (`|`)**: Supports chaining multiple commands together using pipes, redirecting the output of one command to the input of the next.
- **Command History**: A built-in `history` command lists all commands executed in the current session.
- **Termination Report**: Upon exiting the shell (via `exit` or `Ctrl-C`), a detailed report is automatically printed, showing the PID, start time, and execution duration for every command.
- **Exit**: Handles the `Ctrl-C` (`SIGINT`) signal to terminate the shell cleanly.

---

## ⚙️ How to Compile and Run

You can compile and run the shell using a standard C compiler like GCC.

### Compile the code:
```bash
make
```

> The `Makefile` will compile all the files:  
> `helloworld.c`, `fib.c`, `simpleshell.c`

### Run the executable:
```bash
./simpleshell
```

The shell will then display the `SimpleShell>` prompt, ready to accept commands.

---

## 🛠️ Implementation Details

The shell is built with a modular and robust program flow to separate different logical concerns.

### Program Flow
- The `main()` function is kept clean and only responsible for:
  - setting up signal handlers
  - registering the `atexit` termination hook  
- The core logic resides in `shell_loop()`, which continuously:
  - Prints the prompt  
  - Reads a line of user input  
  - Delegates processing to `process_line()`

### Command Parsing
Parsing happens in two stages:
1. **Pipeline Parsing**:  
   `parse_pipeline()` splits commands using the `|` delimiter.  
   Example:  
   ```bash
   cat file.txt | grep "hello" | wc -l
   ```
   becomes three command segments.
2. **Argument Parsing**:  
   Each segment is passed to `split_whitespace()`, which tokenizes by spaces/tabs to separate the command from its arguments.

### Execution Logic
- **Single Commands**:  
  `execute_single_command()` uses the standard `fork()` → `execvp()` → `waitpid()` pattern.
- **Pipelines**:  
  `execute_pipeline_commands()` spawns a child process per command, using:
  - `pipe()` to create communication channels
  - `dup2()` to redirect output/input  
  This effectively chains processes together.

---

## 🚫 Unsupported Features

This shell handles **simple commands and pipelines** only. It does **not** support:

- **Quoted Arguments or Escapes**  
  Example (fails):  
  ```bash
  grep "some phrase" file.txt
  ```

- **I/O Redirection (`>`, `<`, `2>`)**  
  Example (fails):  
  ```bash
  ls -l > output.txt
  ```

- **Background Processes (`&`)**  
  Example (fails):  
  ```bash
  sleep 10 &
  ```

- **Logical Operators (`&&`, `||`)**  
  Example (fails):  
  ```bash
  make && ./my_program
  ```

---

## 👥 Contributions

**Aditya Giri**  
- Implemented `execute_single_command()` using fork–exec–wait.  
- Built the two-stage parsing system (`parse_pipeline`, `split_whitespace`).  
- Designed modular program flow (main loop, input, processing).  
- Implemented memory cleanup functions to prevent leaks.

**Ishank Choudhary**  
- Implemented `execute_pipeline_commands()` with `pipe()` + `dup2()`.  
- Developed command history feature (`HistoryEntry` + `history` command).  
- Added termination report via `atexit()` + `SIGINT` handler.  
- Implemented graceful shutdown.

---
