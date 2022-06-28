#ifndef _OT_SERVER_H_
#define _OT_SERVER_H_

#define MAX_FILE_SIZE   (200*1024) // 200 KB
#define MAX_FILE_SIZE_STR "200KB"
#define SCRATCH_BUFSIZE  8192       /* Scratch buffer size */
#define VFS_PATH_MAXNUM 15
#define MAX_WS_QUEUE_SIZE 5
#define SERVER_IP_LEN 16
extern const char *HTTP_SERVER_TAG;
extern const char *WEB_SOCKET_TAG;

void launch_openthread_br_server(char *ipv4_address);

#endif