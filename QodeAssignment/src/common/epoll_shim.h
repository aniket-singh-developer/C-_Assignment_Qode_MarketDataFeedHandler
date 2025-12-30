#pragma once

#ifdef __APPLE__
#include <cstring>
#include <iostream>
#include <sys/event.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

#define EPOLLIN 0x001
#define EPOLLET 0x80000000
#define EPOLL_CTL_ADD 1
#define EPOLL_CTL_DEL 2
#define EPOLLRDHUP 0x2000
#define EPOLLERR 0x008
#define EPOLLHUP 0x010

typedef union epoll_data {
  void *ptr;
  int fd;
  uint32_t u32;
  uint64_t u64;
} epoll_data_t;

struct epoll_event {
  uint32_t events;
  epoll_data_t data;
};

inline int epoll_create1(int flags) { return kqueue(); }

inline int epoll_ctl(int epfd, int op, int fd, struct epoll_event *event) {
  struct kevent kev;
  int flags = 0;
  int filter = EVFILT_READ; // Default to read

  if (op == EPOLL_CTL_ADD) {
    flags = EV_ADD | EV_ENABLE;
    if (event && (event->events & EPOLLET)) {
      flags |= EV_CLEAR;
    }
  } else if (op == EPOLL_CTL_DEL) {
    flags = EV_DELETE;
  }

  // Capture the data.fd into udata
  void *udata = nullptr;
  if (event) {
    udata = (void *)(uintptr_t)event->data.fd;
  } else {
    udata = (void *)(uintptr_t)fd;
  }

  EV_SET(&kev, fd, filter, flags, 0, 0, udata);
  return kevent(epfd, &kev, 1, nullptr, 0, nullptr);
}

inline int epoll_wait(int epfd, struct epoll_event *events, int maxevents,
                      int timeout) {
  struct timespec ts;
  ts.tv_sec = timeout / 1000;
  ts.tv_nsec = (timeout % 1000) * 1000000;

  std::vector<struct kevent> kev_events(maxevents);

  int n = kevent(epfd, nullptr, 0, kev_events.data(), maxevents,
                 timeout == -1 ? nullptr : &ts);

  if (n < 0)
    return -1;

  for (int i = 0; i < n; ++i) {
    events[i].events = EPOLLIN; // Default to IN
    if (kev_events[i].flags & EV_EOF) {
      events[i].events |= EPOLLHUP | EPOLLRDHUP;
    }
    if (kev_events[i].flags & EV_ERROR) {
      events[i].events |= EPOLLERR;
    }

    events[i].data.fd = (int)(uintptr_t)kev_events[i].udata;
  }
  return n;
}

#else
#include <sys/epoll.h>
#endif
