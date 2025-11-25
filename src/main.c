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
	struct ClientArgs
	{
		int client_fd;
		char directory[1024];
	};

	struct ClientArgs *args = arg;
	int client_fd = args->client_fd;
	char directory[1024];

	strcpy(directory, args->directory);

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

	// printf("Method: %s, Path: %s, Version: %s", method, path, version);

	char response[4096];
	sprintf(response, "HTTP/1.1 404 Not Found\r\n\r\n");

	char msg[1024];
	char filedata[4096];
	char content_type[256];
	int bytes = 0;

	strcpy(content_type, "text/plain");

	if (strcmp(method, "GET") == 0)
	{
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

			sprintf(response, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\n\r\n%s", content_type, strlen(msg), msg);
		}

		// path contains /files/{filename} -> save bytes and change response
		else if (strncmp(path, "/files/", 7) == 0)
		{
			char *filename = path + 7;
			char fullpath[2048];

			strcpy(content_type, "application/octet-stream");

			sprintf(fullpath, "%s/%s", directory, filename);

			FILE *fp = fopen(fullpath, "rb");
			if (!fp)
			{
				sprintf(response, "HTTP/1.1 404 Not Found\r\n\r\n");
				send(client_fd, response, strlen(response), 0);
				close(client_fd);
				return NULL;
			}

			bytes = fread(filedata, 1, sizeof(filedata), fp);
			fclose(fp);

			sprintf(response, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\n\r\n", content_type, bytes);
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
				sprintf(response, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\n\r\n%s", content_type, strlen(value), value);
			}

			p = end + 2;
		}

		// send response to client
		send(client_fd, response, strlen(response), 0);
		if (bytes > 0)
			send(client_fd, filedata, bytes, 0);
	}

	else if (strcmp(method, "POST") == 0)
	{

		long content_length = 0;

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

			if (strcmp(key, "Content-Type") == 0)
			{

				strcpy(content_type, value);
			}
			else if (strcmp(key, "Content-Length") == 0)
			{

				content_length = strtol(value, NULL, 10);
			}

			p = end + 2;

			// char *content_type_start = strstr(p, "Content-Type");	  // find content-type tag
			// char *content_length_start = strstr(p, "Content-Length"); // find content-length tag

			// // if neither exists then break out of loop
			// if (!content_type_start || !content_length_start)
			// 	break;

			// content_type_start += (strlen("Content-Type: "));				  // content type begins after "Content-Type: "
			// int content_type_len = content_length_start - content_type_start; // length of content type

			// memcpy(content_type, content_type_start, content_type_len); // copy content type
			// content_type[content_type_len] = '\0';

			// char *content_length_end = strstr(content_length_start, "\r\n");

			// content_length_start += (strlen("Content-Length: "));
			// int content_length_len = content_length_end - content_length_start;

			// content_length_start[content_length_len] = '\0';
			// content_length = strtol(content_length_start, NULL, 10);

			// char *response_body_start = content_length_end + 4;
			// memcpy(filedata, response_body_start, content_length);
			// filedata[content_length] = '\0';

			// printf("content length: %d, content: %s", content_length, filedata);
		}

		p += 2;
		memcpy(filedata, p, content_length);
		filedata[content_length] = '\0';
		printf("content length: %d, content: %s", content_length, filedata);

		if (strncmp(path, "/files/", 7) == 0)
		{
			char *filename = path + 7;
			char fullpath[2048];

			sprintf(fullpath, "%s/%s", directory, filename);

			FILE *fp = fopen(fullpath, "w");
			if (!fp)
			{
				sprintf(response, "HTTP/1.1 404 Not Found\r\n\r\n");
				send(client_fd, response, strlen(response), 0);
				close(client_fd);
				return NULL;
			}

			fprintf(fp, filedata);
			fclose(fp);

			sprintf(response, "HTTP/1.1 201 Created\r\n\r\n");
		}

		// send response to client
		send(client_fd, response, strlen(response), 0);
	}
	close(client_fd);

	return NULL;
}

int main(int argc, char *argv[])
{

	char directory[1024] = ".";

	// parse flags
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--directory") == 0 && i + 1 < argc)
		{
			strcpy(directory, argv[i + 1]);
		}
	}

	printf("Directory used: %s\n", directory);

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

		// create struct to send through multiple arguments through pthread
		struct ClientArgs
		{
			int client_fd;
			char directory[1024];
		};

		struct sockaddr_in client_addr;
		client_addr_len = sizeof(client_addr);

		// accept incoming client
		int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);

		struct ClientArgs *args = malloc(sizeof(struct ClientArgs));
		args->client_fd = client_fd;
		strcpy(args->directory, directory);

		pthread_t thread;
		pthread_create(&thread, NULL, handle_client, args);
		pthread_detach(thread);
	}

	close(server_fd);

	return 0;
}
