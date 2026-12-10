#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

int main(void){
  const char *wlcm_msg = "Bienvenue dans le Shell ENSEA. \nPour quitter, tapez 'exit'.\n";
  write(1,wlcm_msg,61);
  return 0;
  }


int loop (void){
  void *message = "exit";
  if(read(1,message, 4)){
    return (EXIT_SUCCESS);
  }
  return 0;
}
