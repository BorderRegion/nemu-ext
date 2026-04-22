/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* Simple HTTP Server for NEMU Web Interface
***************************************************************************************/

#include "web.h"
#include <cpu/cpu.h>
#include <memory/paddr.h>
#include <inttypes.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>

#define HTTP_PORT 8080
#define BUFFER_SIZE 8192

static bool server_running = false;
static pthread_t server_thread;
static int server_socket = -1;

static const char *http_status_text(int code) {
  switch (code) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 500: return "Internal Server Error";
    default: return "OK";
  }
}

static void http_build_response(const http_response_t *src, char *resp, size_t *resp_len) {
  const char *content_type = src->content_type[0] ? src->content_type : "text/plain";
  snprintf(resp, *resp_len,
    "HTTP/1.1 %d %s\r\n"
    "Content-Type: %s\r\n"
    "Content-Length: %zu\r\n"
    "Access-Control-Allow-Origin: *\r\n"
    "\r\n"
    "%s",
    src->status_code, http_status_text(src->status_code), content_type, strlen(src->body), src->body);
  *resp_len = strlen(resp);
}

static bool parse_u64_arg(const char *args, const char *key, uint64_t *value) {
  if (args == NULL || key == NULL || value == NULL) {
    return false;
  }

  size_t key_len = strlen(key);
  const char *p = args;
  while (*p != '\0') {
    if (strncmp(p, key, key_len) == 0 && p[key_len] == '=') {
      char *end = NULL;
      unsigned long long parsed = strtoull(p + key_len + 1, &end, 0);
      if (end == p + key_len + 1) {
        return false;
      }
      *value = parsed;
      return true;
    }
    p = strchr(p, '&');
    if (p == NULL) {
      break;
    }
    p++;
  }

  return false;
}

static void parse_request(const char *buf, http_request_t *req) {
  memset(req, 0, sizeof(http_request_t));

  if (strncmp(buf, "GET ", 4) == 0) {
    req->method = HTTP_GET;
    const char *path = buf + 4;
    const char *space = strchr(path, ' ');
    if (space != NULL) {
      size_t path_len = (size_t)(space - path);
      if (path_len < sizeof(req->path)) {
        strncpy(req->path, path, path_len);
        req->path[path_len] = '\0';
      }
    }
  } else if (strncmp(buf, "POST ", 5) == 0) {
    req->method = HTTP_POST;
    const char *path = buf + 5;
    const char *space = strchr(path, ' ');
    if (space != NULL) {
      size_t path_len = (size_t)(space - path);
      if (path_len < sizeof(req->path)) {
        strncpy(req->path, path, path_len);
        req->path[path_len] = '\0';
      }
    }
  }

  const char *qmark = strchr(req->path, '?');
  if (qmark != NULL) {
    strncpy(req->query, qmark + 1, sizeof(req->query) - 1);
    req->path[qmark - req->path] = '\0';
  }

  const char *body = strstr(buf, "\r\n\r\n");
  if (body != NULL) {
    strncpy(req->body, body + 4, sizeof(req->body) - 1);
  }
}

static void handle_api_cpu_state(http_response_t *resp) {
  cpu_state_t state;
  web_get_cpu_state(&state);
  web_format_cpu_json(&state, resp->body, sizeof(resp->body));
  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void handle_api_cpu_regs(http_response_t *resp) {
  cpu_state_t state;
  web_get_cpu_state(&state);

  int offset = snprintf(resp->body, sizeof(resp->body), "[\n");
  for (int i = 0; i < 32; i++) {
    offset += snprintf(resp->body + offset, sizeof(resp->body) - offset,
      "  {\"name\": \"%s\", \"index\": %d, \"value\": \"0x%016" PRIx64 "\"}%s\n",
      web_get_reg_name(i), i, state.gpr[i], (i < 31) ? "," : "");
  }
  snprintf(resp->body + offset, sizeof(resp->body) - offset, "]\n");

  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void handle_api_memory(const char *query, http_response_t *resp) {
  uint64_t addr = 0;
  uint64_t size = 64;

  parse_u64_arg(query, "addr", &addr);
  parse_u64_arg(query, "size", &size);
  if (size > 256) size = 256;

  memory_region_t region;
  web_get_memory(addr, size, &region);

  int offset = snprintf(resp->body, sizeof(resp->body),
    "{\"addr\": \"0x%" PRIx64 "\", \"size\": %" PRIu64 ", \"data\": \"", addr, size);
  for (uint64_t i = 0; i < size; i++) {
    offset += snprintf(resp->body + offset, sizeof(resp->body) - offset, "%02x", region.data[i]);
  }
  snprintf(resp->body + offset, sizeof(resp->body) - offset, "\"}\n");

  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void handle_api_exec_start(const char *body, http_response_t *resp) {
  uint64_t requested = (uint64_t)-1;
  parse_u64_arg(body, "n", &requested);
  cpu_exec(requested);

  snprintf(resp->body, sizeof(resp->body),
    "{\"status\": \"ok\", \"requested\": %" PRIu64 "}", requested);
  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void handle_api_exec_step(http_response_t *resp) {
  cpu_exec(1);
  snprintf(resp->body, sizeof(resp->body), "{\"status\": \"ok\"}");
  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void handle_api_exec_stop(http_response_t *resp) {
  snprintf(resp->body, sizeof(resp->body), "{\"status\": \"ok\"}");
  strcpy(resp->content_type, "application/json");
  resp->status_code = 200;
}

static void route_request(http_request_t *req, http_response_t *resp) {
  resp->status_code = 404;
  strcpy(resp->content_type, "text/plain");
  snprintf(resp->body, sizeof(resp->body), "Not Found");

  if (strcmp(req->path, "/api/cpu/state") == 0 && req->method == HTTP_GET) {
    handle_api_cpu_state(resp);
  } else if (strcmp(req->path, "/api/cpu/regs") == 0 && req->method == HTTP_GET) {
    handle_api_cpu_regs(resp);
  } else if (strcmp(req->path, "/api/memory") == 0 && req->method == HTTP_GET) {
    handle_api_memory(req->query, resp);
  } else if (strcmp(req->path, "/api/exec/start") == 0 && req->method == HTTP_POST) {
    handle_api_exec_start(req->body, resp);
  } else if (strcmp(req->path, "/api/exec/step") == 0 && req->method == HTTP_POST) {
    handle_api_exec_step(resp);
  } else if (strcmp(req->path, "/api/exec/stop") == 0 && req->method == HTTP_POST) {
    handle_api_exec_stop(resp);
  } else if (strcmp(req->path, "/") == 0 || strcmp(req->path, "/index.html") == 0) {
    resp->status_code = 200;
    strcpy(resp->content_type, "text/html");
    snprintf(resp->body, sizeof(resp->body),
      "<!DOCTYPE html><html><head><title>NEMU Monitor</title></head>"
      "<body><h1>NEMU CPU Monitor</h1>"
      "<p><a href=\"/api/cpu/state\">CPU State</a></p>"
      "<p><a href=\"/api/cpu/regs\">Registers</a></p>"
      "</body></html>");
  }
}

static void *handle_client(void *arg) {
  int client_fd = *(int *)arg;
  free(arg);

  char buffer[BUFFER_SIZE];
  ssize_t n = read(client_fd, buffer, sizeof(buffer) - 1);

  if (n > 0) {
    buffer[n] = '\0';

    http_request_t req;
    parse_request(buffer, &req);

    http_response_t resp = {0};
    route_request(&req, &resp);

    char response[BUFFER_SIZE];
    size_t resp_len = sizeof(response);
    http_build_response(&resp, response, &resp_len);

    size_t written = 0;
    while (written < resp_len) {
      ssize_t ret = write(client_fd, response + written, resp_len - written);
      if (ret <= 0) {
        break;
      }
      written += (size_t)ret;
    }
  }

  close(client_fd);
  return NULL;
}

static void *server_worker(void *arg) {
  (void)arg;

  struct sockaddr_in server_addr;
  server_socket = socket(AF_INET, SOCK_STREAM, 0);
  if (server_socket < 0) {
    return NULL;
  }

  int opt = 1;
  setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(HTTP_PORT);

  if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    close(server_socket);
    return NULL;
  }

  listen(server_socket, 5);
  printf("Web server started at http://localhost:%d\n", HTTP_PORT);

  while (server_running) {
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    int *client_fd = malloc(sizeof(int));
    if (client_fd == NULL) {
      break;
    }

    *client_fd = accept(server_socket, (struct sockaddr *)&client_addr, &client_len);
    if (*client_fd >= 0) {
      pthread_t thread;
      pthread_create(&thread, NULL, handle_client, client_fd);
      pthread_detach(thread);
    } else {
      free(client_fd);
    }
  }

  return NULL;
}

void web_init(void) {
  printf("Web interface initialized\n");
}

void web_start(void) {
  if (server_running) return;

  server_running = true;
  pthread_create(&server_thread, NULL, server_worker, NULL);
}

void web_stop(void) {
  if (!server_running) return;

  server_running = false;
  if (server_socket >= 0) {
    close(server_socket);
  }
  pthread_join(server_thread, NULL);
}

void web_get_memory(uint64_t addr, uint64_t size, memory_region_t *region) {
  if (!region) return;
  if (size > sizeof(region->data)) {
    size = sizeof(region->data);
  }

  region->addr = addr;
  region->size = size;

  for (uint64_t i = 0; i < size; i++) {
    region->data[i] = paddr_read(addr + i, 1);
  }
}
