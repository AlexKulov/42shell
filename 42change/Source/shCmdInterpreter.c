#include "42.h"
#include "shHeaders.h"

extern FILE *FileRead(const char *Path, const char *File);
extern long FswCmdInterpreter(char CmdLine[512], double *CmdTime);
extern long FswCmdInterpreter(char CmdLine[512], double *CmdTime);
extern long CustomCmdInterpreter(char CmdLine[512],double *CmdTime);
extern long SimCmdInterpreter(char CmdLine[512],double *CmdTime);
#ifdef _ENABLE_GUI_
long GuiCmdInterpreter(char CmdLine[512], double *CmdTime);
#endif

void shCmdInterpreter(void)
{
    static FILE *CmdFile;
    static char CmdLine[512];
    static double CmdTime;
    long NewCmdProcessed;

    static long First = 1;
    static long CmdFileActive = 1;

    if (First) {
        First = 0;
        if (!strcmp(CmdFileName,"NONE"))
            CmdFileActive = 0;
        else {
            CmdFile = FileOpen(InOutPath,CmdFileName,"rt");
            fgets(CmdLine,512,CmdFile);
            fgets(CmdLine,512,CmdFile);
            sscanf(CmdLine,"%lf",&CmdTime);
            if (!strncmp(CmdLine,"EOF",3)) {
                fclose(CmdFile);
                printf("Reached CmdScript EOF at Time = %lf\n",SimTime);
                CmdFileActive = 0;
            }
        }
    }

    while (CmdTime <= SimTime+0.5*DTSIM && CmdFileActive) {
        NewCmdProcessed = FALSE;
        /* Look for known command patterns */

        /* Skip Comment Lines */
        if (!strncmp(CmdLine," ",1) ||
            !strncmp(CmdLine,"//",2) ||
            !strncmp(CmdLine,"#",1) ||
            !strncmp(CmdLine,"\n",1) ||
            !strncmp(CmdLine,"\r",1) ||
            !strncmp(CmdLine,"%",1)) NewCmdProcessed = TRUE;

        /* Sim Commands */
        else if (SimCmdInterpreter(CmdLine,&CmdTime))
            NewCmdProcessed = TRUE;

        /* Visualization Commands */
        #ifdef _ENABLE_GUI_
        else if (GuiCmdInterpreter(CmdLine,&CmdTime))
            NewCmdProcessed = TRUE;
        #endif

        /* FSW Commands */
        else if (FswCmdInterpreter(CmdLine,&CmdTime))
            NewCmdProcessed = TRUE;

        /* Custom Commands */
        else if (CustomCmdInterpreter(CmdLine,&CmdTime))
            NewCmdProcessed = TRUE;

        /* If any match found, get next command */
        if (NewCmdProcessed) {
            printf("%s",CmdLine);
            fgets(CmdLine,512,CmdFile);
            sscanf(CmdLine,"%lf",&CmdTime);
            if (!strncmp(CmdLine,"EOF",3)) {
                fclose(CmdFile);
                printf("Reached CmdScript EOF at Time = %lf\n",SimTime);
                CmdFileActive = 0;
            }
            fflush(stdout);
        }
    }
}
