#include <stdio.h>
#include "message.h"


extern void outer_msg(void);

int main()
{
   outer_msg();
   return 0;
  }
