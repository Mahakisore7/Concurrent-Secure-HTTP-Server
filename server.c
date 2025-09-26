// --- Standard Library Headers ---
#include <stdio.h>      // For standard I/O (printf, perror, fopen, etc.)
#include <stdlib.h>     // For general utilities (malloc, free, exit)
#include <string.h>     // For string manipulation (strcmp, strcpy, strstr, etc.)

// --- POSIX/UNIX System Headers ---
#include <unistd.h>     // For POSIX system calls (read, write, fork, close, etc.)
#include <sys/socket.h> // For the main socket API functions
#include <netinet/in.h> // For internet address structures (sockaddr_in)
#include <sys/wait.h>   // For waitpid() to clean up child ("zombie") processes
#include <signal.h>     // For signal() to handle system signals like SIGCHLD
#include <sys/stat.h>   // For stat() to get file information (size, existence)

// --- Global Configuration Constants ---
#define PORT 8080               // The port number our server will listen on
#define BUFFER_SIZE 4096        // The size of our read/write buffers (4KB)
#define WEBROOT "./www"         // The root folder where website files are stored

// --- Function Prototypes ---
const char *get_mime_type(const char *filename);
void handle_sigchld(int sig);
void handle_client(int client_socket);
void serve_error_page(int client_socket, const char* http_status, const char* filepath);


/**
 * @brief  The main entry point of the server application.
 * Sets up the listening socket and enters the main accept loop.
 */
int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);

    // --- 1. Set up the listening socket ---
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // This option allows the socket to be reused immediately after the server is
    // stopped, preventing "Address already in use" errors during development.
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }

    // Configure the address for the socket to bind to.
    address.sin_family = AF_INET; // IPv4
    address.sin_addr.s_addr = INADDR_ANY; // Listen on all available network interfaces
    address.sin_port = htons(PORT); // Convert port to network byte order

    // Bind the socket to the configured address and port.
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    // Start listening for incoming connections. The backlog (10) is the max
    // number of pending connections the kernel will queue.
    if (listen(server_fd, 10) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    // --- 2. Set up the signal handler for child processes ---
    // This tells the OS to run our handle_sigchld function whenever a child process
    // terminates, which is essential for preventing zombie processes.
    signal(SIGCHLD, handle_sigchld);

    // A user-friendly step: create the web root directory if it doesn't exist.
    mkdir(WEBROOT, 0755); // 0755 gives rwx permissions to owner, rx to group/others

    printf("Server listening on http://localhost:%d, serving files from '%s'\n", PORT, WEBROOT);

    // --- 3. The main server loop ---
    while (1) {
        // The accept() call blocks (waits) here until a new client connects.
        // It returns a new socket descriptor for that specific connection.
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept failed");
            continue; // Ignore this failed connection and wait for the next one
        }

        // Create a new child process to handle this client.
        if (fork() == 0) {
            // --- This is the CHILD process ---
            close(server_fd); // The child doesn't need the main listener socket.
            handle_client(new_socket); // Handle the entire request.
            exit(0); // The child's job is done, so it exits.
        } else {
            // --- This is the PARENT process ---
            // The parent doesn't need the connection-specific socket.
            close(new_socket);
            // The parent immediately loops back to accept() to wait for the next client.
        }
    }

    return 0; // This line is never reached in this infinite loop design.
}

/**
 * @brief  This function is the "event handler" for the SIGCHLD signal.
 * It cleans up any terminated child processes to prevent them from becoming zombies.
 */
void handle_sigchld(int sig) {
    // The WNOHANG option makes waitpid non-blocking. The loop ensures we reap
    // all children that may have terminated around the same time.
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

// ==============================================================================
// === NEW HELPER FUNCTION TO SERVE CUSTOM ERROR PAGES ==========================
// ==============================================================================
/**
 * @brief  Reads a specific error file (like 404.html) and sends it to the client.
 * @param  client_socket The socket to send the response to.
 * @param  http_status The full status line (e.g., "HTTP/1.1 404 Not Found").
 * @param  filepath The local path to the error HTML file.
 */
void serve_error_page(int client_socket, const char* http_status, const char* filepath) {
    FILE *file = fopen(filepath, "rb");
    if (file == NULL) {
        // Fallback if the error HTML file itself is missing or can't be read.
        char response[BUFFER_SIZE];
        sprintf(response, "%s\r\nContent-Length: 0\r\n\r\n", http_status);
        write(client_socket, response, strlen(response));
        return;
    }

    // Get the size of the error file
    struct stat filestat;
    stat(filepath, &filestat);
    long file_size = filestat.st_size;

    // Read the file content into memory
    char *file_content = malloc(file_size);
    if (file_content == NULL) { // Check if malloc failed
        fclose(file);
        // Not much we can do here, just close the connection
        return;
    }
    fread(file_content, 1, file_size, file);
    fclose(file);

    // Prepare headers and send the response
    char header[BUFFER_SIZE];
    sprintf(header, "%s\r\nContent-Type: text/html\r\nContent-Length: %ld\r\n\r\n", http_status, file_size);
    write(client_socket, header, strlen(header));
    write(client_socket, file_content, file_size);
    free(file_content);
}


/**
 * @brief  Handles the entire HTTP request/response cycle for a single client.
 * This function is executed by each child process.
 * @param  client_socket The socket descriptor for the connected client.
 */
void handle_client(int client_socket) {
    char buffer[BUFFER_SIZE] = {0};
    char method[16], uri[256], version[16];
    char filepath[512];
    struct stat filestat;

    // Read the client's HTTP request from the socket into our buffer.
    long bytes_read = read(client_socket, buffer, BUFFER_SIZE - 1);
    if (bytes_read <= 0) {
        close(client_socket);
        return; // Connection closed or error
    }
    buffer[bytes_read] = '\0'; // Ensure the buffer is a null-terminated string.

    // Parse the first line of the request to get the method and URI.
    sscanf(buffer, "%s %s %s", method, uri, version);
    printf("Request received: %s %s\n", method, uri);

    // If the browser requests the root "/", default to serving our educational index page.
    if (strcmp(uri, "/") == 0) {
        strcpy(uri, "/public/index.html");
    }

    // Construct the full local file path and perform a security check.
    snprintf(filepath, sizeof(filepath), "%s%s", WEBROOT, uri);
    if (strstr(filepath, "..") != NULL) {
        // Path traversal attack detected! Send a "400 Bad Request" response.
        char *response = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
        write(client_socket, response, strlen(response));
        close(client_socket);
        return;
    }

    // --- UPDATED LOGIC to serve custom error pages ---

    // 1. Check if the file exists using stat().
    if (stat(filepath, &filestat) < 0) {
        // stat() failed, which means the file doesn't exist. Serve the custom 404.html page.
        printf("File not found, serving custom 404 page.\n");
        serve_error_page(client_socket, "HTTP/1.1 404 Not Found", "./www/public/404.html");
    } else {
        // The file exists. Now, try to open it to check for read permissions.
        FILE *file = fopen(filepath, "rb");
        if (file == NULL) {
            // fopen() failed, likely due to permissions. Serve the custom 403.html page.
            printf("Access denied, serving custom 403 page.\n");
            serve_error_page(client_socket, "HTTP/1.1 403 Forbidden", "./www/public/403.html");
        } else {
            // 2. Success! We can serve the file.
            long file_size = filestat.st_size;
            char *file_content = malloc(file_size);

            if (file_content == NULL) {
                // Failed to allocate memory. Send a 500 Internal Server Error.
                fclose(file);
                char *response = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\n\r\n";
                write(client_socket, response, strlen(response));
            } else {
                // Read the entire file into our allocated buffer.
                fread(file_content, 1, file_size, file);
                fclose(file);

                // Prepare the HTTP success headers, getting the correct MIME type.
                char header[BUFFER_SIZE];
                sprintf(header, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %ld\r\n\r\n", get_mime_type(filepath), file_size);

                // Send the headers, then send the file content.
                write(client_socket, header, strlen(header));
                write(client_socket, file_content, file_size);

                printf("Served file: %s\n", filepath);
                free(file_content); // Clean up the memory we allocated.
            }
        }
    }

    // Close the connection to this client.
    close(client_socket);
}

/**
 * @brief  A simple helper function to guess the MIME type from a filename.
 * @param  filename The name of the file to check.
 * @return A string literal representing the MIME type.
 */
const char *get_mime_type(const char *filename) {
    if (strstr(filename, ".html")) return "text/html";
    if (strstr(filename, ".css")) return "text/css";
    if (strstr(filename, ".js")) return "application/javascript";
    if (strstr(filename, ".jpg")) return "image/jpeg";
    if (strstr(filename, ".png")) return "image/png";
    return "application/octet-stream"; // A generic binary file type
}
