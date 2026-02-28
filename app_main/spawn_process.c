#ifndef __spawn_process__
#define __spawn_process__

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <sys/types.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static void waitUntilBrokerReady(int32_t channel) {
  ssize_t len = 0;
  char onebyte;
  char word[128];
  ssize_t offset = 0;
  memset(word, 0, sizeof(word));
  /* @brief Start receiving mosquitto_broker stderr output to parent process.
   * once mosquitto broker running, it prints to stderr "running" */
  while (1) {
    /* let mosquitto broker settled down so that subscriber will be able to
     * connect to broker. */
    len = read(channel, (void *)&onebyte, 1);
    if (offset >= sizeof(word)) {
      offset = 0;
      memset(word, 0, sizeof(word));
    } else if (len > 0 && ' ' == onebyte) {
      ///@brief Null terminate the word.
      // word[offset] = '\0';
      // fprintf(stderr, "fn:%s:%d %s %s\n", __func__, __LINE__, " Mosquitto
      // broker output:", word);
      offset = 0;
      memset(word, 0, sizeof(word));
      continue;
    } else if (len > 0 && '\n' == onebyte) {
      ///@brief Null terminate the word.
      word[offset] = '\0';
      // fprintf(stderr, "fn:%s:%d %s %s\n", __func__, __LINE__, " Mosquitto
      // broker output:", word);
      /*@brief broker is running, we can start mosquitto_sub - subscriber now.
       */
      if (!strncmp("running", word, 7)) {
        fprintf(stderr, "fn:%s:%d %s\n", __func__, __LINE__,
                " Mosquitto broker is running");
        close(channel);
        break;
      }
    } else {
      word[offset++] = onebyte;
    }
  }
  // fprintf(stderr, "fn:%s:%d %s\n", __func__, __LINE__, " Mosquitto broker is
  // running");
}

int main(int argc, char *argv[]) {
  pid_t pid;
  int32_t Fd[2];
  if (pipe(Fd)) {
    fprintf(stderr, "%s:%d %s", __FUNCTION__, __LINE__,
            "pipe for mqtt publisher gnmi server is failed\n");
    return (-1);
  }

  fflush(stdout);
  fflush(stderr);

  ///@brief
  pid = fork();
  if (pid) {
    // Parent Process
    char *_argv[] = {"/app/mosquitto", "-c", "/app/mosquitto.conf", "-p",
                     "1883",
                     //"-d",
                     NULL};
    ///@brief Close the write end of the pipe.
    close(Fd[0]);
    ///@brief Redirect stderr to the read end of the pipe
    close(2);
    dup(Fd[1]);
    ///@brief Redirect stdout to the read end of the pipe
    close(1);
    dup(Fd[1]);
    if (execvp(_argv[0], _argv) < 0) {
      fprintf(stderr, "%s:%d %s\n", basename(__FILE__), __LINE__,
              "Spawning of mosquitto broker is failed");
      perror("Error:");
    }
  } else {
    // Child Process
    ///@brief Close the write end of the pipe.
    close(Fd[1]);
    // Redirect stderr to pipe Fd[0]
    close(stderr);
    dup(Fd[0]);
    // Redirect stdout to pipe Fd[0]
    close(stdout);
    dup(Fd[0]);
    ///@brief Wait until mosquitto broker is ready.
    fprintf(stderr, "fn:%s:%d %s\n", __func__, __LINE__,
            " Waiting until mosquitto broker is ready");
    // Fd[0] will receive both output of stderr & stdout
    waitUntilBrokerReady(Fd[0]);
    fprintf(stderr, "fn:%s:%d %s\n", __func__, __LINE__,
            " Mosquitto broker is ready");
    ///@brief This is a Parent Process.
    char *serverArg[] = {"/app/app", NULL};
    ///@brief Spawn the RPC server.
    fprintf(stderr, "fn:%s:%d %s\n", __func__, __LINE__, "Spawning RPC server");
    if (execvp(serverArg[0], serverArg) < 0) {
      fprintf(stderr, "%s:%d %s\n", basename(__FILE__), __LINE__,
              "Spawning of RPC server is failed");
    }
  }
}

#endif
