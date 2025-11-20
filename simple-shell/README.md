# Custom Shell - Project Architecture

A custom shell implementation with both command-line and web-based interfaces, developed using a modular and layered architecture to make the code easy to manage, extend, and debug.

## Project Overview

This project consists of two main components:
1. **Core Shell** - A C-based shell implementation with full POSIX shell features
2. **Web Interface** - A Node.js-based web UI that provides a browser-based terminal emulator

---

## Codebase Info

- **Repository:** https://github.com/snehaKh819/simple-shell-2.git
- **Active Branches:** `main` / `master`
- **Key Files:** `src/main.c`, `src/parser.c`, `src/exec.c`, `src/jobs.c`, `src/builtins.c`, `src/signals.c`
- **Recent Updates:**
  - Added pipe handling, I/O redirection, and signal management
  - Resolved `waitpid` issues and expanded automated testing

---

## Architecture Overview

The project follows a modular architecture with clear separation of concerns:

### 1. Core Shell Architecture

The core shell workflow is divided into four main stages:

#### 1.1 Input and Prompt Handling

The shell runs in a continuous loop.

•	In **interactive mode**, it uses `readline()` to display a prompt and read user input.

•	In **non-interactive mode** (e.g., scripts), it uses `getline()` without showing a prompt.

Command history is also supported through readline.

#### 1.2 Parsing and Tokenization

User input is tokenized into commands, arguments, and operators like:

`|`, `>`, `>>`, `<`, `&`

The parser identifies whether the command is:

•	A built-in command

•	An external command

•	A pipeline

•	A redirected command

•	A background job

This logic is handled in `parser.c`.

#### 1.3 Command Execution

•	**Built-in commands** (`cd`, `pwd`, `echo`, `exit`, `jobs`) are executed directly without creating new processes.

•	**External commands** use `fork()` and `execvp()` to run child processes.

•	**Pipes** are implemented using `pipe()` and multiple forks.

•	**Redirection** modifies file descriptors before execution.

Execution logic is managed in `exec.c`.

#### 1.4 Process Control and Signals

•	Commands with `&` run in the background, and their PIDs are stored in a jobs table.

•	The `jobs` command displays running background processes.

•	`SIGCHLD` and `waitpid()` are used to clean up finished processes.

•	`Ctrl+C` is handled using signal overrides so it doesn't kill the shell.

Job and signal handling are implemented in `jobs.c` and `signals.c`.

---

### 2. Web Interface Architecture

The web interface provides a browser-based terminal emulator that communicates with the core shell through a Node.js backend server.

#### 2.1 Frontend (Client-Side)

**File:** `web-ui/index.html`

The frontend consists of:

•	**Terminal Emulator UI** - A styled terminal interface that mimics a command-line environment
  - Real-time command input/output display
  - Color-coded output (stdout, stderr, commands)
  - Scrollable terminal history
  - Interactive command suggestions

•	**User Interface Features:**
  - Command history navigation (Arrow Up/Down keys)
  - Keyboard shortcuts (Ctrl+C, Ctrl+D)
  - Clickable command examples
  - Responsive design for different screen sizes

•	**Client-Side JavaScript:**
  - Handles user input and keyboard events
  - Communicates with backend via REST API
  - Manages terminal state and output rendering
  - Implements command history and signal handling

#### 2.2 Backend Server

**File:** `web-ui/server.js`

The Node.js HTTP server provides:

•	**Shell Process Management:**
  - Spawns and manages the compiled shell executable as a child process
  - Maintains a persistent shell session across multiple commands
  - Handles shell process lifecycle (start, restart on exit)
  - Manages command execution queue

•	**REST API Endpoints:**
  - `POST /api/command` - Executes shell commands and returns stdout, stderr, and exit codes
  - `POST /api/signal` - Sends signals (SIGINT, SIGTERM) to running processes
  - Static file serving for the web UI assets

•	**Session Management:**
  - Maintains a single shell session per server instance
  - Uses ready markers (`__SHELL_READY__`) to synchronize command execution
  - Implements command queuing to handle concurrent requests
  - Manages timeouts and error recovery

•	**Communication Protocol:**
  - Commands are sent to the shell process via stdin
  - Output is captured from stdout/stderr
  - Status codes are extracted from output markers
  - Results are returned as JSON to the frontend

#### 2.3 Web UI Workflow

1. **User Input** → Frontend captures command from input field
2. **API Request** → Frontend sends POST request to `/api/command` with command
3. **Command Queue** → Backend queues command if shell is busy
4. **Shell Execution** → Backend writes command to shell process stdin
5. **Output Capture** → Backend captures stdout/stderr until ready marker
6. **Response** → Backend returns JSON with stdout, stderr, and exit code
7. **Display** → Frontend renders output in terminal emulator

---

## File Organization

### Core Shell Files

•	`main.c` → Shell loop and orchestration
•	`parser.c` → Tokenizing and parsing
•	`exec.c` → Command execution
•	`builtins.c` → Built-in command implementations
•	`jobs.c` → Background process tracking
•	`signals.c` → Signal handling
•	`shell.h` → Shared declarations and structures
•	`Makefile` → Build configuration

### Web Interface Files

•	`web-ui/index.html` → Frontend UI and client-side JavaScript
•	`web-ui/server.js` → Node.js HTTP server and API endpoints
•	`web-ui/package.json` → Node.js dependencies and scripts
•	`web-ui/bg-image.jpg` → Background image for UI

---

## Integration Points

The web UI integrates with the core shell by:

1. **Process Spawning:** The Node.js server spawns the compiled shell executable (`bin/shell`) as a child process
2. **Standard I/O Communication:** Commands are sent via stdin, and output is captured from stdout/stderr
3. **Signal Forwarding:** The web UI can forward signals (Ctrl+C) to the shell process
4. **Session Persistence:** The shell session persists across multiple commands, maintaining state (current directory, environment variables, etc.)

---

## Features

### Core Shell Features

✅ Built-in commands (cd, pwd, echo, jobs, exit)
✅ External command execution
✅ I/O Redirection (>, >>, <)
✅ Pipeline support (| operator)
✅ Background jobs (& operator)
✅ Signal handling (Ctrl+C & Ctrl+D)
✅ Command history with readline
✅ Job control and management

### Web Interface Features

✅ Browser-based terminal emulator
✅ Real-time command execution
✅ Color-coded output display
✅ Command history navigation
✅ Keyboard shortcuts support
✅ Interactive command suggestions
✅ Responsive design
✅ Signal handling (Ctrl+C, Ctrl+D)

---

## Usage

### Running the Core Shell

```bash
cd simple-shell
make
./bin/shell
```

### Running the Web Interface

```bash
cd simple-shell/web-ui
npm install
npm start
```

Then open `http://localhost:3000` in your browser.

---

## Technology Stack

- **Core Shell:** C (POSIX)
- **Web Backend:** Node.js (HTTP server)
- **Web Frontend:** HTML5, CSS3, JavaScript (Vanilla)
- **Build System:** Make
