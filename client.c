#include <stdio.h>      /* printf, sprintf */
#include <stdlib.h>     /* exit, atoi, malloc, free */
#include <unistd.h>     /* read, write, close */
#include <string.h>     /* memcpy, memset */
#include <sys/socket.h> /* socket, connect */
#include <netinet/in.h> /* struct sockaddr_in, struct sockaddr */
#include <netdb.h>      /* struct hostent, gethostbyname */
#include <arpa/inet.h>
#include <stdbool.h> /* bool */
#include "helper.h"
#include "request.h"
#include "parson.h"

#define HOST "63.32.125.183"
#define PORT 8081

#define MAX_MOVIES 1024
static int movies_cache[MAX_MOVIES];
static size_t movies_count = 0;

int get_response_code(char *response)
{
    char *start = NULL;
    char *end = NULL;
    char code[4];

    start = strstr(response, "HTTP/1.1 ");
    if (start == NULL)
    {
        return -1;
    }
    start = start + strlen("HTTP/1.1 ");

    end = strstr(start, " ");
    if (end == NULL)
    {
        return -1;
    }

    strncpy(code, start, end - start);
    code[end - start] = '\0';
    return atoi(code);
}

char command[BUFLEN] = {0};
char cookie[BUFLEN] = {0};
char jwt_token[BUFLEN] = {0};

int main(int argc, char *argv[])
{
    int sockfd = -1;

    while (1)
    {
        fgets(command, BUFLEN, stdin);
        command[strcspn(command, "\n")] = 0;
        if (strcmp(command, "login_admin") == 0)
        {
            if (strlen(cookie) != 0)
            {
                printf("ERROR : Admin already logged in!\n");
                continue;
            }

            char username[LINELEN];
            char password[LINELEN];

            printf("username=");
            fflush(stdout);
            fgets(username, LINELEN, stdin);
            username[strcspn(username, "\n")] = 0;

            printf("password=");
            fflush(stdout);
            fgets(password, LINELEN, stdin);
            password[strcspn(password, "\n")] = 0;

            JSON_Value *json_value = json_value_init_object();
            JSON_Object *json_object = json_value_get_object(json_value);
            json_object_set_string(json_object, "username", username);
            json_object_set_string(json_object, "password", password);

            char *data = json_serialize_to_string(json_value);
            char *body_data = data;

            char *request = compute_post_request(HOST, "/api/v1/tema/admin/login", "application/json", &body_data, 1, NULL, 0);

            sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            int status_code = get_response_code(response);
            if ((status_code >= 200) && (status_code < 300))
            {
                printf("SUCCESS : Admin logged in successfully!\n");

                char *cookie_start = strstr(response, "Set-Cookie: ");
                if (cookie_start != NULL)
                {
                    cookie_start += strlen("Set-Cookie: ");
                    char *cookie_end = strstr(cookie_start, ";");
                    if (cookie_end != NULL)
                    {
                        strncpy(cookie, cookie_start, cookie_end - cookie_start);
                        cookie[cookie_end - cookie_start] = '\0';
                    }
                }
            }
            else
            {
                printf("ERROR : Admin login failed!\n");
            }

            json_free_serialized_string(data);
            free(request);
            free(response);
            json_value_free(json_value);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "add_user") == 0)
        {
            if (strlen(cookie) == 0)
            {
                printf("ERROR : Admin not logged in!\n");
                continue;
            }
            else
            {
                sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);

                char username[LINELEN];
                char password[LINELEN];

                printf("username=");
                fgets(username, LINELEN, stdin);
                username[strcspn(username, "\n")] = 0;

                printf("password=");
                fgets(password, LINELEN, stdin);
                password[strcspn(password, "\n")] = 0;

                JSON_Value *json_value = json_value_init_object();
                JSON_Object *json_object = json_value_get_object(json_value);
                json_object_set_string(json_object, "username", username);
                json_object_set_string(json_object, "password", password);

                char *data = calloc(BUFLEN, sizeof(char));
                json_serialize_to_buffer(json_value, data, BUFLEN);

                char *body_data = data;
                char *cookies = cookie;

                char *request = compute_post_request(HOST, "/api/v1/tema/admin/users", "application/json", &body_data, 1, &cookies, 1);
                send_to_server(sockfd, request);
                char *response = receive_from_server(sockfd);

                int status_code = get_response_code(response);
                if ((status_code >= 200) && (status_code < 300))
                {
                    printf("SUCCESS : User %s with password %s added successfully!\n", username, password);
                }
                else if (status_code == 400)
                {
                    printf("ERROR : User already exists!\n");
                }
                else if ((status_code == 401) || (status_code == 403))
                {
                    printf("ERROR : Admin status required!\n");
                }
                else
                {
                    printf("ERROR : User addition failed!\n");
                }

                free(data);
                free(request);
                free(response);
                json_value_free(json_value);
                close_connection(sockfd);
                continue;
            }
        }
        else if (strcmp(command, "get_users") == 0)
        {
            if (strlen(cookie) == 0)
            {
                printf("ERROR : Admin not logged in!\n");
                continue;
            }
            else
            {
                sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);

                char *cookies = cookie;

                char *request = compute_get_request(HOST, "/api/v1/tema/admin/users", NULL, &cookies, 1);
                send_to_server(sockfd, request);
                char *response = receive_from_server(sockfd);

                int status_code = get_response_code(response);
                if ((status_code >= 200) && (status_code < 300))
                {
                    printf("SUCCESS : received users successfully!\n");
                    char *json_start = strstr(response, "{");
                    if (json_start)
                    {
                        JSON_Value *root = json_parse_string(json_start);
                        JSON_Object *root_obj = json_value_get_object(root);
                        JSON_Array *users = json_object_get_array(root_obj, "users");

                        for (size_t i = 0; i < json_array_get_count(users); i++)
                        {
                            JSON_Object *user = json_array_get_object(users, i);
                            int index = (int)json_object_get_number(user, "id");
                            const char *username = json_object_get_string(user, "username");
                            const char *password = json_object_get_string(user, "password");
                            printf("#%d %s:%s\n", index, username, password);
                        }
                        json_value_free(root);
                    }
                }
                else if ((status_code == 401) || (status_code == 403))
                {
                    printf("ERROR : Admin status required!\n");
                }
                else
                {
                    printf("ERROR : User retrieval failed!\n");
                }

                free(request);
                free(response);
                close_connection(sockfd);
                continue;
            }
        }
        else if (strcmp(command, "delete_user") == 0)
        {
            if (strlen(cookie) == 0)
            {
                printf("ERROR: Admin not logged in\n");
                continue;
            }

            char username[LINELEN];
            printf("username=");
            fgets(username, LINELEN, stdin);
            username[strcspn(username, "\n")] = 0;

            if (strlen(username) > 970)
            {
                printf("ERROR: Username too long\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN, "/api/v1/tema/admin/users/%s", username);

            if (strlen(cookie) > 3000)
            {
                printf("ERROR: Cookie too long!\n");
                continue;
            }

            sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);

            char request[BUFLEN] = {0};

            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "DELETE %s HTTP/1.1\r\n", url);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Host: %s\r\n", HOST);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Cookie: %s\r\n", cookie);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Content-Length: 0\r\n\r\n");

            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            int status_code = get_response_code(response);
            if ((status_code >= 200) && (status_code < 300))
            {
                printf("SUCCESS: User deleted\n");
            }
            else if (status_code == 403 || status_code == 401)
            {
                printf("ERROR: Admin status require!\n");
            }
            else if (status_code == 404)
            {
                printf("ERROR: Invalid usernaem\n");
            }
            else
            {
                printf("ERROR: Delete failed\n");
            }

            free(response);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "logout_admin") == 0)
        {
            if (strlen(cookie) == 0)
            {
                printf("ERROR : Admin not logged in\n");
            }
            else
            {
                cookie[0] = '\0';
                printf("SUCCESS : Admin logged out successfully!\n");
            }
            continue;
        }
        else if (strcmp(command, "login") == 0)
        {
            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            char admin_username[LINELEN], username[LINELEN], password[LINELEN];

            printf("admin_username=");
            fgets(admin_username, LINELEN, stdin);
            admin_username[strcspn(admin_username, "\n")] = 0;

            printf("username=");
            fgets(username, LINELEN, stdin);
            username[strcspn(username, "\n")] = 0;

            printf("password=");
            fgets(password, LINELEN, stdin);
            password[strcspn(password, "\n")] = 0;

            JSON_Value *root_value = json_value_init_object();
            JSON_Object *root_object = json_value_get_object(root_value);

            json_object_set_string(root_object, "admin_username", admin_username);
            json_object_set_string(root_object, "username", username);
            json_object_set_string(root_object, "password", password);

            char *json_payload = json_serialize_to_string(root_value);
            char *body_data[1] = {json_payload};

            char *request = compute_post_request(
                HOST,
                "/api/v1/tema/user/login",
                "application/json",
                body_data,
                1,
                NULL,
                0);

            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                char *set_cookie = strstr(response, "Set-Cookie: ");
                if (set_cookie)
                {
                    set_cookie += strlen("Set-Cookie: ");
                    char *end = strchr(set_cookie, ';');
                    if (end)
                        *end = '\0';

                    memset(cookie, 0, sizeof(cookie));
                    strncpy(cookie, set_cookie, sizeof(cookie) - 1);
                }

                char *body = strstr(response, "\r\n\r\n");
                if (body != NULL)
                {
                    body += 4;

                    JSON_Value *json_val = json_parse_string(body);
                    if (json_val)
                    {
                        JSON_Object *obj = json_value_get_object(json_val);
                        const char *token = json_object_get_string(obj, "token");

                        if (token)
                        {
                            memset(jwt_token, 0, sizeof(jwt_token));
                            strncpy(jwt_token, token, sizeof(jwt_token) - 1);
                        }

                        json_value_free(json_val);
                    }
                }

                printf("SUCCESS: Autentificare reușită\n");
            }
            else if (strstr(response, "Credent") != NULL)
            {
                printf("ERROR: Credențialele nu se potrivesc.\n");
            }
            else if (strstr(response, "Reautentificare") != NULL)
            {
                printf("ERROR: Reautentificare necesară.\n");
            }

            json_free_serialized_string(json_payload);
            json_value_free(root_value);
            free(request);
            free(response);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "get_access") == 0)
        {
            if (strlen(cookie) == 0)
            {
                printf("ERROR : Not logged in\n");
                continue;
            }

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);

            char *cookies[] = {cookie};
            char *request = compute_get_request(HOST, "/api/v1/tema/library/access", NULL, cookies, 1);

            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            char *token_start = strstr(response, "{\"token\":\"");
            if (token_start)
            {
                token_start += strlen("{\"token\":\"");
                char *token_end = strchr(token_start, '"');
                if (token_end)
                {
                    *token_end = '\0';
                    token_start[strcspn(token_start, "\r\n")] = '\0';

                    strcpy(jwt_token, token_start);
                    printf("SUCCESS: received JWT token\n");
                }
                else
                {
                    printf("ERROR: invalid token\n");
                }
            }
            else
            {
                printf("ERROR: didnt get access\n");
            }

            free(request);
            free(response);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "get_movies") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: access token not found\n");
                continue;
            }

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: could not open connection\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char *line = calloc(LINELEN, 1);

            snprintf(line, LINELEN, "GET /api/v1/tema/library/movies HTTP/1.1");
            compute_message(message, line);

            snprintf(line, LINELEN, "Host: %s", HOST);
            compute_message(message, line);

            size_t auth_len = strlen(jwt_token) + sizeof("Authorization: Bearer ") + 1;
            char *auth_line = malloc(auth_len);
            snprintf(auth_line, auth_len, "Authorization: Bearer %s", jwt_token);
            compute_message(message, auth_line);
            free(auth_line);

            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                char *body = strstr(response, "\r\n\r\n");
                if (body)
                {
                    body += 4;
                    JSON_Value *val = json_parse_string(body);
                    if (val)
                    {
                        JSON_Object *root = json_value_get_object(val);
                        JSON_Array *movies = json_object_get_array(root, "movies");

                        movies_count = json_array_get_count(movies);
                        for (size_t i = 0; i < movies_count; ++i)
                        {
                            JSON_Object *m = json_array_get_object(movies, i);
                            movies_cache[i] = (int)json_object_get_number(m, "id");
                        }

                        printf("SUCCESS: Lista filmelor\n");
                        for (size_t i = 0; i < json_array_get_count(movies); ++i)
                        {
                            JSON_Object *m = json_array_get_object(movies, i);
                            int id = (int)json_object_get_number(m, "id");
                            const char *title = json_object_get_string(m, "title");
                            printf("#%d %s\n", id, title ? title : "(null)");
                        }
                        json_value_free(val);
                    }
                    else
                    {
                        printf("ERROR: JSON invalid\n");
                    }
                }
                else
                {
                    printf("ERROR: invalid response from server\n");
                }
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: access token not found\n");
            }
            else
            {
                printf("ERROR: server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(line);
            free(response);
            continue;
        }
        else if (strcmp(command, "get_movie") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char id[LINELEN];
            printf("id=");
            fgets(id, LINELEN, stdin);
            id[strcspn(id, "\n")] = 0;
            if (strspn(id, "0123456789") != strlen(id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char *line = calloc(LINELEN, 1);

            sprintf(line, "GET /api/v1/tema/library/movies/%s HTTP/1.1", id);
            compute_message(message, line);

            sprintf(line, "Host: %s", HOST);
            compute_message(message, line);

            sprintf(line, "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);

            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                char *body = strstr(response, "\r\n\r\n");
                if (body)
                {
                    body += 4;
                    JSON_Value *val = json_parse_string(body);
                    JSON_Object *movie = val ? json_value_get_object(val) : NULL;
                    if (movie)
                    {
                        printf("SUCCESS: Movie details\n");
                        printf("title: %s\n", json_object_get_string(movie, "title"));
                        printf("year: %d\n", (int)json_object_get_number(movie, "year"));
                        printf("description: %s\n", json_object_get_string(movie, "description"));
                        const char *rating_str = json_object_get_string(movie, "rating");
                        if (rating_str)
                        {
                            printf("rating: %s\n", rating_str);
                        }
                        else
                        {
                            printf("rating: (null)\n");
                        }
                    }
                    else
                    {
                        printf("ERROR: JSON invalid.\n");
                    }
                    json_value_free(val);
                }
                else
                {
                    printf("ERROR: Raspuns invalid de la server.\n");
                }
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(line);
            free(response);
            continue;
        }
        else if (strcmp(command, "add_movie") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fără acces library\n");
                continue;
            }
            else
            {

                char title[LINELEN], description[LINELEN], buffer[LINELEN];
                int year;
                float rating;

                printf("title=");
                fgets(title, sizeof(title), stdin);
                title[strcspn(title, "\n")] = 0;

                printf("year=");
                fgets(buffer, sizeof(buffer), stdin);
                sscanf(buffer, "%d", &year);

                printf("description=");
                fgets(description, sizeof(description), stdin);
                description[strcspn(description, "\n")] = 0;

                printf("rating=");
                fgets(buffer, sizeof(buffer), stdin);
                sscanf(buffer, "%f", &rating);

                JSON_Value *root_val = json_value_init_object();
                JSON_Object *root_obj = json_value_get_object(root_val);
                json_object_set_string(root_obj, "title", title);
                json_object_set_number(root_obj, "year", year);
                json_object_set_string(root_obj, "description", description);
                json_object_set_number(root_obj, "rating", rating);

                char *json_payload = json_serialize_to_string(root_val);

                char *request = compute_post_request(
                    HOST,
                    "/api/v1/tema/library/movies",
                    "application/json",
                    &json_payload,
                    1,
                    NULL,
                    0);

                char *auth_header = malloc(LINELEN);
                sprintf(auth_header, "Authorization: Bearer %s", jwt_token);

                char *insert_point = strstr(request, "\r\n\r\n");
                size_t header_len = insert_point - request;

                char *modified_request = malloc(strlen(request) + strlen(auth_header) + 10);
                strncpy(modified_request, request, header_len);
                modified_request[header_len] = '\0';

                strcat(modified_request, "\r\n");
                strcat(modified_request, auth_header);
                strcat(modified_request, insert_point);

                int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
                send_to_server(sockfd, modified_request);
                char *response = receive_from_server(sockfd);

                int status_code = get_response_code(response);

                if (status_code >= 200 && status_code < 300)
                {
                    printf("SUCCESS: Film adăugat\n");
                }
                else if (status_code == 401 || status_code == 403)
                {
                    printf("ERROR: Fără access library.\n");
                }
                else if (status_code == 400)
                {
                    printf("ERROR: Date invalide sau incomplete.\n");
                }
                else
                {
                    printf("ERROR: Răspuns neașteptat de la server.\n");
                }

                close_connection(sockfd);
                free(auth_header);
                free(request);
                free(response);
                json_free_serialized_string(json_payload);
                json_value_free(root_val);
                continue;
            }
        }
        else if (strcmp(command, "delete_movie") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char id[LINELEN];
            printf("id=");
            fgets(id, LINELEN, stdin);
            id[strcspn(id, "\n")] = 0;

            if (strspn(id, "0123456789") != strlen(id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN, "/api/v1/tema/library/movies/%s", id);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);

            char request[BUFLEN] = {0};
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "DELETE %s HTTP/1.1\r\n", url);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Host: %s\r\n", HOST);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Authorization: Bearer %s\r\n", jwt_token);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Content-Length: 0\r\n");
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Connection: close\r\n\r\n");

            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Film sters cu succes\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Delete failed (cod %d)\n", code);
            }

            free(response);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "update_movie") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char id[LINELEN];
            printf("id=");
            fgets(id, LINELEN, stdin);
            id[strcspn(id, "\n")] = 0;
            if (strspn(id, "0123456789") != strlen(id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char title[LINELEN] = "";
            char description[LINELEN] = "";
            char buffer[LINELEN];
            int year = -1;
            float rating = -1.0f;

            printf("title=");
            fgets(title, LINELEN, stdin);
            title[strcspn(title, "\n")] = 0;

            printf("year=");
            fgets(buffer, LINELEN, stdin);
            if (buffer[0] != '\n')
                sscanf(buffer, "%d", &year);

            printf("description=");
            fgets(description, LINELEN, stdin);
            description[strcspn(description, "\n")] = 0;

            printf("rating=");
            fgets(buffer, LINELEN, stdin);
            if (buffer[0] != '\n')
                sscanf(buffer, "%f", &rating);

            JSON_Value *root_val = json_value_init_object();
            JSON_Object *root_obj = json_value_get_object(root_val);

            if (strlen(title) > 0)
                json_object_set_string(root_obj, "title", title);
            if (year != -1)
                json_object_set_number(root_obj, "year", year);
            if (strlen(description) > 0)
                json_object_set_string(root_obj, "description", description);
            if (rating != -1.0f)
                json_object_set_number(root_obj, "rating", rating);

            char *json_payload = json_serialize_to_string(root_val);

            char url[BUFLEN];
            snprintf(url, BUFLEN, "/api/v1/tema/library/movies/%s", id);

            char request[BUFLEN] = {0};
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "PUT %s HTTP/1.1\r\n", url);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Host: %s\r\n", HOST);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Authorization: Bearer %s\r\n", jwt_token);
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Content-Type: application/json\r\n");
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Content-Length: %zu\r\n", strlen(json_payload));
            snprintf(request + strlen(request), BUFLEN - strlen(request),
                     "Connection: close\r\n\r\n");

            strncat(request, json_payload, BUFLEN - strlen(request) - 1);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            send_to_server(sockfd, request);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Film actualizat cu succes\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else if (code == 400)
            {
                printf("ERROR: Date invalide sau incomplete.\n");
            }
            else
            {
                printf("ERROR: Raspuns neasteptat (cod %d).\n", code);
            }

            free(response);
            close_connection(sockfd);
            json_free_serialized_string(json_payload);
            json_value_free(root_val);
            continue;
        }
        else if (strcmp(command, "get_collections") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char *line = calloc(LINELEN, 1);

            snprintf(line, LINELEN, "GET /api/v1/tema/library/collections HTTP/1.1");
            compute_message(message, line);
            snprintf(line, LINELEN, "Host: %s", HOST);
            compute_message(message, line);
            snprintf(line, LINELEN, "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                char *body = strstr(response, "\r\n\r\n");
                if (body)
                {
                    body += 4;
                    JSON_Value *val = json_parse_string(body);
                    if (val)
                    {
                        JSON_Array *cols = NULL;
                        JSON_Value_Type t = json_value_get_type(val);

                        if (t == JSONArray)
                        {
                            cols = json_value_get_array(val);
                        }
                        else if (t == JSONObject)
                        {
                            JSON_Object *root = json_value_get_object(val);
                            cols = json_object_get_array(root, "collections");
                        }

                        if (cols)
                        {
                            printf("SUCCESS: Lista colectiilor\n");
                            for (size_t i = 0; i < json_array_get_count(cols); ++i)
                            {
                                JSON_Object *c = json_array_get_object(cols, i);
                                int id = (int)json_object_get_number(c, "id");
                                const char *title = json_object_get_string(c, "title");
                                printf("#%d: %s\n", id, title ? title : "(null)");
                            }
                        }
                        else
                        {
                            printf("ERROR: JSON valid, dar nu e array de colectii.\n");
                        }

                        json_value_free(val);
                    }
                    else
                    {
                        printf("ERROR: JSON invalid.\n");
                    }
                }
                else
                {
                    printf("ERROR: Raspuns invalid.\n");
                }
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(line);
            free(response);
            continue;
        }
        else if (strcmp(command, "get_collections") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char *line = calloc(LINELEN, 1);

            snprintf(line, LINELEN,
                     "GET /api/v1/tema/library/collections HTTP/1.1");
            compute_message(message, line);
            snprintf(line, LINELEN, "Host: %s", HOST);
            compute_message(message, line);
            snprintf(line, LINELEN,
                     "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                char *body = strstr(response, "\r\n\r\n");
                if (body)
                {
                    body += 4;
                    JSON_Value *val = json_parse_string(body);
                    if (val && json_value_get_type(val) == JSONArray)
                    {
                        JSON_Array *cols = json_value_get_array(val);
                        printf("SUCCESS: Lista colecțiilor\n");
                        for (size_t i = 0; i < json_array_get_count(cols); ++i)
                        {
                            JSON_Object *c = json_array_get_object(cols, i);
                            int id = (int)json_object_get_number(c, "id");
                            const char *title = json_object_get_string(c, "title");
                            printf("#%d: %s\n", id, title ? title : "(null)");
                        }
                    }
                    else
                    {
                        printf("ERROR: JSON invalid sau nu e array.\n");
                    }
                    if (val)
                        json_value_free(val);
                }
                else
                {
                    printf("ERROR: Răspuns invalid de la server.\n");
                }
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(line);
            free(response);
            continue;
        }
        else if (strcmp(command, "get_collection") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char id[LINELEN];
            printf("id=");
            fgets(id, LINELEN, stdin);
            id[strcspn(id, "\n")] = '\0';
            if (strlen(id) == 0 || strspn(id, "0123456789") != strlen(id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN,
                     "/api/v1/tema/library/collections/%s", id);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            size_t cap = strlen(jwt_token) + strlen(url) + strlen(HOST) + 128;
            char *message = calloc(cap, 1);
            char line[LINELEN];

            snprintf(line, sizeof(line), "GET %s HTTP/1.1", url);
            compute_message(message, line);
            snprintf(line, sizeof(line), "Host: %s", HOST);
            compute_message(message, line);
            snprintf(line, sizeof(line),
                     "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                char *body = strstr(response, "\r\n\r\n");
                if (body)
                {
                    body += 4;
                    JSON_Value *val = json_parse_string(body);
                    JSON_Object *col = val ? json_value_get_object(val) : NULL;
                    if (col)
                    {
                        printf("SUCCESS: Detalii colecție\n");
                        printf("title: %s\n",
                               json_object_get_string(col, "title"));
                        printf("owner: %s\n",
                               json_object_get_string(col, "owner"));

                        JSON_Array *movies =
                            json_object_get_array(col, "movies");
                        for (size_t i = 0; movies && i < json_array_get_count(movies); ++i)
                        {
                            JSON_Object *m = json_array_get_object(movies, i);
                            int mid = (int)json_object_get_number(m, "id");
                            const char *mt = json_object_get_string(m, "title");
                            printf("#%d: %s\n", mid, mt ? mt : "(null)");
                        }
                    }
                    else
                    {
                        printf("ERROR: JSON invalid.\n");
                    }
                    if (val)
                        json_value_free(val);
                }
                else
                {
                    printf("ERROR: Răspuns invalid de la server.\n");
                }
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(response);
            continue;
        }
        else if (strcmp(command, "add_collection") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char title[LINELEN], buf[LINELEN];
            int num_movies;

            printf("title=");
            if (!fgets(title, LINELEN, stdin))
            {
                printf("ERROR: Input error.\n");
                continue;
            }
            title[strcspn(title, "\n")] = '\0';
            if (strlen(title) == 0)
            {
                printf("ERROR: Date invalide sau incomplete.\n");
                continue;
            }

            printf("num_movies=");
            if (!fgets(buf, LINELEN, stdin))
            {
                printf("ERROR: Input error.\n");
                continue;
            }
            num_movies = atoi(buf);
            if (num_movies < 1)
            {
                printf("ERROR: num_movies invalid.\n");
                continue;
            }

            JSON_Value *root_val = json_value_init_object();
            JSON_Object *root_obj = json_value_get_object(root_val);
            json_object_set_string(root_obj, "title", title);

            JSON_Value *arr_val = json_value_init_array();
            JSON_Array *arr = json_value_get_array(arr_val);

            for (int i = 0; i < num_movies; ++i)
            {
                int mid;
                printf("movie_id[%d]=", i);
                if (!fgets(buf, LINELEN, stdin))
                {
                    printf("ERROR: Input error.\n");
                    break;
                }
                mid = atoi(buf);
                json_array_append_number(arr, mid);
            }
            json_object_set_value(root_obj, "movies", arr_val);

            char *json_payload = json_serialize_to_string(root_val);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                json_free_serialized_string(json_payload);
                json_value_free(root_val);
                continue;
            }

            size_t cap = strlen(jwt_token) + strlen(HOST) + strlen(json_payload) + 200;
            char *message = calloc(cap, 1);
            char line[LINELEN];

            snprintf(line, sizeof(line),
                     "POST /api/v1/tema/library/collections HTTP/1.1");
            compute_message(message, line);
            snprintf(line, sizeof(line), "Host: %s", HOST);
            compute_message(message, line);
            snprintf(line, sizeof(line),
                     "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            compute_message(message, "Content-Type: application/json");
            snprintf(line, sizeof(line),
                     "Content-Length: %zu", strlen(json_payload));
            compute_message(message, line);
            compute_message(message, "Connection: close");
            compute_message(message, "");
            compute_message(message, json_payload);

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Colecție adăugată\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 400)
            {
                printf("ERROR: Date invalide sau incomplete.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(response);
            json_free_serialized_string(json_payload);
            json_value_free(root_val);
            continue;
        }
        else if (strcmp(command, "delete_collection") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char id[LINELEN];
            printf("id=");
            fgets(id, LINELEN, stdin);
            id[strcspn(id, "\n")] = 0;

            if (strspn(id, "0123456789") != strlen(id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN, "/api/v1/tema/library/collections/%s", id);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);

            size_t line_len = strlen(url) + 18;
            char *line = malloc(line_len);
            snprintf(line, line_len, "DELETE %s HTTP/1.1", url);
            compute_message(message, line);
            free(line);

            line = malloc(strlen(HOST) + 7);
            snprintf(line, strlen(HOST) + 7, "Host: %s", HOST);
            compute_message(message, line);
            free(line);

            size_t auth_len = strlen(jwt_token) + 25;
            line = malloc(auth_len);
            snprintf(line, auth_len, "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            free(line);

            compute_message(message, "Content-Length: 0");
            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);

            int code = get_response_code(response);
            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Colectie stearsa\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            close_connection(sockfd);
            free(message);
            free(response);
            continue;
        }
        else if (strcmp(command, "add_movie_to_collection") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char coll_id[LINELEN], movie_id[LINELEN];
            printf("collection_id=");
            fgets(coll_id, LINELEN, stdin);
            coll_id[strcspn(coll_id, "\n")] = '\0';
            if (strspn(coll_id, "0123456789") != strlen(coll_id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            printf("movie_id=");
            fgets(movie_id, LINELEN, stdin);
            movie_id[strcspn(movie_id, "\n")] = '\0';
            if (strspn(movie_id, "0123456789") != strlen(movie_id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN,
                     "/api/v1/tema/library/collections/%s/movies", coll_id);

            JSON_Value *body_val = json_value_init_object();
            JSON_Object *body_obj = json_value_get_object(body_val);
            json_object_set_number(body_obj, "id", atoi(movie_id));
            char *json_payload = json_serialize_to_string(body_val);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                json_free_serialized_string(json_payload);
                json_value_free(body_val);
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char line[LINELEN];

            snprintf(line, LINELEN, "POST %s HTTP/1.1", url);
            compute_message(message, line);

            snprintf(line, LINELEN, "Host: %s", HOST);
            compute_message(message, line);

            snprintf(line, LINELEN, "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);

            compute_message(message, "Content-Type: application/json");

            snprintf(line, LINELEN, "Content-Length: %zu", strlen(json_payload));
            compute_message(message, line);

            compute_message(message, "Connection: close");
            compute_message(message, "");

            compute_message(message, json_payload);

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Film adăugat în colecție\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 400)
            {
                printf("ERROR: Date invalide sau incomplete.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            free(message);
            free(response);
            json_free_serialized_string(json_payload);
            json_value_free(body_val);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "delete_movie_from_collection") == 0)
        {
            if (strlen(jwt_token) == 0)
            {
                printf("ERROR: Fara acces library.\n");
                continue;
            }

            char coll_id[LINELEN], movie_id[LINELEN];
            printf("collection_id=");
            if (!fgets(coll_id, LINELEN, stdin))
            {
                printf("ERROR: Input error.\n");
                continue;
            }
            coll_id[strcspn(coll_id, "\n")] = '\0';
            if (strlen(coll_id) == 0 ||
                strspn(coll_id, "0123456789") != strlen(coll_id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            printf("movie_id=");
            if (!fgets(movie_id, LINELEN, stdin))
            {
                printf("ERROR: Input error.\n");
                continue;
            }
            movie_id[strcspn(movie_id, "\n")] = '\0';
            if (strlen(movie_id) == 0 ||
                strspn(movie_id, "0123456789") != strlen(movie_id))
            {
                printf("ERROR: ID invalid.\n");
                continue;
            }

            char url[BUFLEN];
            snprintf(url, BUFLEN,
                     "/api/v1/tema/library/collections/%s/movies/%s",
                     coll_id, movie_id);

            int sockfd = open_connection(HOST, PORT, AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0)
            {
                printf("ERROR: Nu pot deschide conexiunea.\n");
                continue;
            }

            char *message = calloc(BUFLEN, 1);
            char line[LINELEN];

            snprintf(line, sizeof(line), "DELETE %s HTTP/1.1", url);
            compute_message(message, line);
            snprintf(line, sizeof(line), "Host: %s", HOST);
            compute_message(message, line);
            snprintf(line, sizeof(line),
                     "Authorization: Bearer %s", jwt_token);
            compute_message(message, line);
            compute_message(message, "Connection: close");
            compute_message(message, "");

            send_to_server(sockfd, message);
            char *response = receive_from_server(sockfd);
            int code = get_response_code(response);

            if (code >= 200 && code < 300)
            {
                printf("SUCCESS: Film șters din colecție\n");
            }
            else if (code == 401 || code == 403)
            {
                printf("ERROR: Fara acces library.\n");
            }
            else if (code == 404)
            {
                printf("ERROR: ID invalid.\n");
            }
            else
            {
                printf("ERROR: Server returned %d\n", code);
            }

            free(message);
            free(response);
            close_connection(sockfd);
            continue;
        }
        else if (strcmp(command, "logout") == 0)
        {
            memset(jwt_token, 0, sizeof(jwt_token));
            memset(cookie, 0, sizeof(cookie));
            printf("SUCCESS : User logged out\n");
        }
        else if (strcmp(command, "exit") == 0)
        {
            close_connection(sockfd);
            break;
        }
        else
        {
            printf("ERROR : Command not found!\n");
        }
    }
    return 0;
}
