#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>

void *handle_client(void *arg)
{
	int client_fd = *(int *)arg;
	free(arg);
	printf("Client connected\n");

	char request[2048];

	int n = recv(client_fd, request, sizeof(request) - 1, 0);
	request[n] = '\0';

	char method[10], path[1024], version[20];

	char *p = request; // pointer to start of request

	char *method_end = strchr(p, ' '); // get HTTP method end (e.g -> GET)
	memcpy(method, p, method_end - p);
	method[method_end - p] = '\0';

	p = method_end + 1;

	char *path_end = strchr(p, ' '); // get end of URL
	memcpy(path, p, path_end - p);
	path[path_end - p] = '\0';

	p = path_end + 1;

	char *version_end = strstr(p, "\r\n"); // get end of version
	memcpy(version, p, version_end - p);
	version[version_end - p] = '\0';

	p = version_end + 2;

	printf("Method: %s, Path: %s, Version: %s", method, path, version);

	char response[4096];
	sprintf(response, "HTTP/1.1 404 Not Found\r\n\r\n");

	char msg[1024];

	// path is empty -> valid
	if (strcmp(path, "/") == 0)
	{
		sprintf(response, "HTTP/1.1 200 OK\r\n\r\n");
	}

	// path contains /echo/{str} -> change response accordingly
	else if (strncmp(path, "/echo/", 6) == 0)
	{
		char *start = path + 6;
		strcpy(msg, start);

		sprintf(response, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %d\r\n\r\n%s", strlen(msg), msg);
	}

	// loop through each header
	while (p && !(p[0] == '\r' && p[1] == '\n'))
	{

		char *colon = strchr(p, ':');  // find colon seperating key value pair
		char *end = strstr(p, "\r\n"); // find end of the string (ends in "\r\n")

		// if neither exists then break out of loop
		if (!colon || !end)
			break;

		int key_len = colon - p;		 // length of the key (from start of string to colon)
		int val_len = end - (colon + 2); // length of value (from colon + 2 (skip ": ") to end of string)

		char key[256], value[1024];

		memcpy(key, p, key_len); // copy raw bytes of key from p to key
		key[key_len] = '\0';

		memcpy(value, colon + 2, val_len); // copy raw bytes of value from p to value
		value[val_len] = '\0';

		if (strcmp(key, "User-Agent") == 0)
		{
			sprintf(response, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %d\r\n\r\n%s", strlen(value), value);
		}

		p = end + 2;
	}

	// send response to client
	send(client_fd, response, strlen(response), 0);

	close(client_fd);

	return NULL;
}

int main()
{
	// Disable output buffering
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);

	// You can use print statements as follows for debugging, they'll be visible when running tests.
	printf("Logs from your program will appear here!\n");

	// TODO: Uncomment the code below to pass the first stage

	int server_fd, client_addr_len;

	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1)
	{
		printf("Socket creation failed: %s...\n", strerror(errno));
		return 1;
	}

	// Since the tester restarts your program quite often, setting SO_REUSEADDR
	// ensures that we don't run into 'Address already in use' errors
	int reuse = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
	{
		printf("SO_REUSEADDR failed: %s \n", strerror(errno));
		return 1;
	}

	struct sockaddr_in serv_addr = {
		.sin_family = AF_INET,
		.sin_port = htons(4221),
		.sin_addr = {htonl(INADDR_ANY)},
	};

	if (bind(server_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) != 0)
	{
		printf("Bind failed: %s \n", strerror(errno));
		return 1;
	}

	int connection_backlog = 20;
	if (listen(server_fd, connection_backlog) != 0)
	{
		printf("Listen failed: %s \n", strerror(errno));
		return 1;
	}

	printf("server running...\n");

	while (1)
	{

		struct sockaddr_in client_addr;
		client_addr_len = sizeof(client_addr);

		// accept incoming client
		int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);

		int *fd_copy = malloc(sizeof(int));
		*fd_copy = client_fd;

		pthread_t thread;
		pthread_create(&thread, NULL, handle_client, fd_copy);
		pthread_detach(thread);
	}

	close(server_fd);

	return 0;
}
