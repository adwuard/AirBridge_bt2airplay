#pragma once
#include <sys/types.h>
#include <sys/socket.h>

ssize_t test_sendto(int fd, const void *data, size_t length, int flags,
                    const struct sockaddr *address, socklen_t size);
