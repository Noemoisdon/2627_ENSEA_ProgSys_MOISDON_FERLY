#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

char line[100];
char *exit_msg = "exit";

int main(void){
  const char *wlcm_msg = "Bienvenue dans le Shell ENSEA. \nPour quitter, tapez 'exit'.\n";
  write(1,wlcm_msg,sizeof(wlcm_msg));
  
  
  // Boucle de lecture toussa toussa
  while(1){
    if(fgets(line,sizeof(line),stdin) == exit_msg){
      return  EXIT_SUCCESS ;
    }
  }
  return 0;
}


