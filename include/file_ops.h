#ifndef FILE_OPS_H
#define FILE_OPS_H

/* Student 3: file and link operations */

int cmd_myunlink_demo(int argc, char *argv[]);  /* myunlink_demo file          */    
int cmd_mylink(int argc, char *argv[]);         /* mylink target name          */
int cmd_mysymlink(int argc, char *argv[]);      /* mysymlink target link_name  */
int cmd_myreadlink(int argc, char *argv[]);     /* myreadlink link_name        */
int cmd_mychmod(int argc, char *argv[]);        /* mychmod mode file           */
int cmd_myumask(int argc, char *argv[]);        /* myumask mask                */
int cmd_myunlink(int argc, char *argv[]);       /* myunlink file               */

#endif
