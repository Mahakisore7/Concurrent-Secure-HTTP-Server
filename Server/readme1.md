# Simple Concurrent & Secure HTTP Server in C

A lightweight, multi-process web server written in C that demonstrates core operating systems concepts including socket programming, process management, file I/O, and system-level security through UNIX permissions. This project was developed as a practical application of OS fundamentals.

## 📖 Table of Contents

* Overview
* Key Features
* Tech Stack
* Architecture Explained
* Getting Started
* Prerequisites
* Installation & Compilation
* Security Setup (Important!)
* Usage: Running the Server
* Public Mode (Secure)
* Admin Mode (Development)
* System Calls Deep Dive


## 🔭 Overview

This program is a robust HTTP/1.1 server capable of serving static files from a local directory. It is built to handle multiple client requests simultaneously by creating a dedicated child process for each incoming connection using the `fork()` system call.

A key feature of this server is its implementation of a permission-based security model. By leveraging UNIX users and file permissions, the server can serve public content to anyone while restricting access to sensitive admin content. This is achieved by running the server process itself as a low-privilege user, demonstrating the Principle of Least Privilege.

## ✨ Key Features

This project successfully implements 9 core functionalities:

1. **Concurrent Client Handling**: Uses a `fork()`-based multi-process model to handle many clients at once without blocking.
2. **Static File Serving**: Serves any file type from a designated webroot directory.
3. **Permission-Based Access Control**: Uses UNIX file permissions to serve public and admin content based on the user running the server process.
4. **HTTP Request Parsing**: Parses the first line of an HTTP GET request to determine the requested file URI.
5. **Proper HTTP Responses**: Constructs and sends `200 OK`, `403 Forbidden`, and `404 Not Found` headers.
6. **MIME Type Detection**: Automatically determines the `Content-Type` based on the file extension.
7. **Path Traversal Protection**: Includes security checks to prevent users from accessing files outside the webroot.
8. **Request Logging**: Prints a log of incoming requests to the standard output for real-time monitoring.
9. **Zombie Process Reaping**: Includes a signal handler for `SIGCHLD` to properly clean up terminated child processes.

## 🛠️ Tech Stack

* **Language**: C
* **Core APIs**:

  * POSIX Sockets API: For network communication (`socket`, `bind`, `listen`, `accept`).
  * UNIX Process Control API: For concurrency and security (`fork`, `waitpid`, `signal`, `exit`).
  * UNIX File System API: For permissions and file access (`stat`, `chmod`, `chown`).
  * Standard C Libraries: For file I/O (`fopen`, `fread`) and memory management (`malloc`, `free`).

## 🏛️ Architecture Explained

The server uses a process-per-request concurrency model combined with a system-level security model.

1. A single parent process starts, creates the main listening socket, and enters an infinite `while(1)` loop.
2. The parent waits for new connections using `accept()`.
3. When a client connects, the parent calls `fork()` to create a child process.
4. The child process handles all communication, checks file permissions, serves files or returns `403 Forbidden`, then exits.
5. The parent closes its copy of the client socket and loops back to `accept()` for the next connection.

## 🚀 Getting Started

### Prerequisites

You will need:

* A UNIX-like OS (Linux, macOS, or WSL on Windows)
* **sudo** access
* **GCC**
* **Make** (optional)

Install on Debian/Ubuntu:

```bash
sudo apt update
sudo apt install build-essential
```

### Installation & Compilation

```bash
git clone https://github.com/your-username/your-repo-name.git
cd your-repo-name
gcc server.c -o server
```

## 🔒 Security Setup (Important!)

Before running for the first time, set up users and directory permissions.

1. **Create low-privilege user**:

```bash
sudo adduser --system --no-create-home --group www-server
```

2. **Create directories**:

```bash
mkdir -p www/public
mkdir -p www/admin
```

3. **Create sample files**:

```bash
echo '<h1>This is the Public Page</h1>' > www/public/index.html
echo '<h2>Admin Dashboard</h2><p>Secret admin data here!</p>' > www/admin/dashboard.html
```

4. **Set ownership**:

```bash
sudo chown -R www-server:www-server www/public
sudo chown -R your_user:your_user www/admin
```

5. **Set permissions**:

```bash
sudo chmod -R 755 www/public
sudo chmod -R 701 www/admin
```

## 💻 Usage: Running the Server

### Public Mode (Secure)

Run as the low-privilege user:

```bash
sudo -u www-server ./server
```

Test:

* Public page: `http://localhost:8080/public/index.html` → 200 OK
* Admin page: `http://localhost:8080/admin/dashboard.html` → 403 Forbidden

### Admin Mode (Development)

Run as yourself:

```bash
./server
```

Test:

* Public page: loads successfully
* Admin page: loads successfully

## 🔬 System Calls Deep Dive

* **Networking**: `socket()`, `bind()`, `listen()`, `accept()`
* **Process Control**: `fork()`, `waitpid()`, `signal()`, `exit()`
* **File System**: `stat()`, `chmod()`, `chown()`
* **Memory/File I/O**: `fopen()`, `fread()`, `malloc()`, `free()`
* **Cleanup**: `close()`

