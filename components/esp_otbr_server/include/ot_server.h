#pragma once

#define MAX_FILE_SIZE   (200*1024) // 200 KB
#define MAX_FILE_SIZE_STR "200KB"
#define SCRATCH_BUFSIZE  8192       /* Scratch buffer size */
#define VFS_PATH_MAXNUM 15
#define MAX_WS_QUEUE_SIZE 5
#define SERVER_IPV4_LEN 16

void launch_openthread_br_server(void);
