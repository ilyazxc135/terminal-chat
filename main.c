#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_CLIENTS 100
#define BUFFER_SIZE 1024
#define NAME_SIZE 32

typedef struct {
    int socket;
    char name[NAME_SIZE];
} Client;

Client clients[MAX_CLIENTS];
int num_clients = 0;

void broadcast_message(char *message, int sender_socket) {
    for (int i = 0; i < num_clients; ++i) {
        if (clients[i].socket != sender_socket) {
            send(clients[i].socket, message, strlen(message), 0);
        }
    }
}

void remove_client(int client_socket) {
    for (int i = 0; i < num_clients; ++i) {
        if (clients[i].socket == client_socket) {
            for (int j = i; j < num_clients - 1; ++j) {
                clients[j] = clients[j + 1];
            }
            num_clients--;
            break;
        }
    }
}

int main(int argc, char *argv[]) {
    int server = socket(AF_INET, SOCK_STREAM, 0);

    if (server < 0) {
        perror("SOCKET\n");
        return 1;
    }

    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("BIND\n");
        close(server);
        return 1;
    }
    printf("Port 8080 is open\n");

    if (listen(server, 5) < 0) {
        perror("LISTEN\n");
        close(server);
        return 1;
    }

    printf("Server in listen mode\n");

    fd_set read_fds;
    int max_fd = server;

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(server, &read_fds);
        max_fd = server;

        for (int i = 0; i < num_clients; ++i) {
            FD_SET(clients[i].socket, &read_fds);
            if (clients[i].socket > max_fd) {
                max_fd = clients[i].socket;
            }
        }
        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity < 0) {
            perror("ACTIVITY\n");
            continue;
        }

        if (FD_ISSET(server, &read_fds)) {
            int client = accept(server, NULL, NULL);
            if (client < 0) {
                perror("CLIENT\n");
                continue;
            }

            clients[num_clients].socket = client;
            clients[num_clients].name[0] = '\0';
            num_clients++;
            printf("New chat client connected. Total clients: %d\n",
                   num_clients);

            send(client, "Please enter your name: \n", 26, 0);
        }

        for (int i = 0; i < num_clients; ++i) {
            int current_socket = clients[i].socket;

            if (FD_ISSET(current_socket, &read_fds)) {
                char buffer[BUFFER_SIZE];

                int num_bytes =
                    recv(current_socket, buffer, sizeof(buffer) - 1, 0);

                if (num_bytes <= 0) {
                    if (clients[i].name[0] != '\0') {
                        printf("Client %s disconnected\n", clients[i].name);
                        char full_message[BUFFER_SIZE + NAME_SIZE + 4];
                        snprintf(full_message, sizeof(full_message),
                                 "%s left the chat\n", clients[i].name);
                        broadcast_message(full_message, current_socket);
                    }
                    close(current_socket);
                    remove_client(current_socket);
                    continue;
                }

                buffer[num_bytes] = '\0';

                while (num_bytes > 0 && (buffer[num_bytes - 1] == '\n' ||
                                         buffer[num_bytes - 1] == '\r')) {
                    buffer[--num_bytes] = '\0';
                }
                if (clients[i].name[0] == '\0') {
                    strcpy(clients[i].name, buffer);
                    printf("Client %s joined the chat\n", clients[i].name);
                    char full_message[BUFFER_SIZE + NAME_SIZE + 4];
                    snprintf(full_message, sizeof(full_message),
                             "%s joined the chat!\n", clients[i].name);
                    broadcast_message(full_message, current_socket);
                } else {
                    printf("Received from %s: %s\n", clients[i].name, buffer);
                    char full_message[BUFFER_SIZE + NAME_SIZE + 4];
                    snprintf(full_message, sizeof(full_message), "[%s]: %s\n",
                             clients[i].name, buffer);
                    broadcast_message(full_message, current_socket);
                }
            }
        }
    }
    close(server);
    return 0;
}
