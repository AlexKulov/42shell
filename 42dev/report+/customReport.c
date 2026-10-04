#include "42.h"
#include "Common.h"
#include "fswAlg.h"
#include "fswMode.h"

void customReport(void){
    static char frameName = 'L';

    /* Массивы файловых дескрипторов: по одному на каждый КА */
    static FILE ** bodyAxisFiles = NULL;
    static FILE ** pVecFiles     = NULL;
    static FILE ** wbnFiles      = NULL;
    static FILE ** latlngFiles   = NULL;

    static long initialized = 0;
    int i;

    /* --- 1. Инициализация файлов (однократно) --- */
    if (!initialized) {
        initialized = 1;

        bodyAxisFiles    = (FILE **) calloc(Nsc, sizeof(FILE *));
        pVecFiles        = (FILE **) calloc(Nsc, sizeof(FILE *));
        wbnFiles         = (FILE **) calloc(Nsc, sizeof(FILE *));
        latlngFiles      = (FILE **) calloc(Nsc, sizeof(FILE *));

        char filename[80];
        for (i = 0; i < Nsc; i++) {
            sprintf(filename, "bodyAxis%c_SC%d.42", frameName, i);
            bodyAxisFiles[i] = FileOpen(InOutPath, filename, "w");

            sprintf(filename, "pVec%c_SC%d.42", frameName, i);
            pVecFiles[i] = FileOpen(InOutPath, filename, "w");

            sprintf(filename, "wbn_SC%d.42", i);
            wbnFiles[i] = FileOpen(InOutPath, filename, "w");

            sprintf(filename, "latlng_SC%d.42", i);
            latlngFiles[i] = FileOpen(InOutPath, filename, "w");
        }
    }

    double bodyAxisInFindFrame[3] = {1,0,0};
    double pVecInFindFrame[3] = {1,0,0};
    double latDeg = 0, lngDeg = 0;


    for(int i=0;i<Nsc;i++){
        PointingOrientationType * pointMode =
            SC2PointingOrientation(&SC[i]);
        /* --- 2. Расчёт необходимых параметров - если возможно --- */
        if(pointMode && !pointMode->Init){
            double CN[3][3] = {{1,0,0},
                               {0,1,0},
                               {0,0,1}};

            if(frameName == 'O'){
                FindCON(SC[0].PosN,SC[i].VelN, CN);
            }
            else{
                double wln[3] = {0};
                FindCLN(SC[0].PosN,SC[i].VelN, CN,wln);
            }
            double CBN[3][3] = {0};
            Q2C(SC[i].B[0].qn, CBN);

            static uint8_t axis = 2; //2 -Y
            MxV(CN, CBN[axis], bodyAxisInFindFrame);
            MxV(CN, pointMode->pVecN, pVecInFindFrame);
            lagLngPointing(&SC[i], SC[i].AC.Cmd.PriVec.R, &latDeg, &lngDeg);

            /* --- 3. Запись в файлы (одна строка за вызов) --- */
            if (OutFlag){
                double unixTime = CivilTime + SEC_2000_1970;
                fprintf(bodyAxisFiles[i], "%lf %lf %lf %lf\n", unixTime,
                        bodyAxisInFindFrame[0],
                        bodyAxisInFindFrame[1],
                        bodyAxisInFindFrame[2]);

                fprintf(pVecFiles[i], "%lf %lf %lf %lf\n", unixTime,
                        pVecInFindFrame[0],
                        pVecInFindFrame[1],
                        pVecInFindFrame[2]);

                fprintf(wbnFiles[i], "%lf %lf %lf %lf %lf\n",  unixTime,
                        MAGV(SC[i].B[0].wn),
                        SC[i].B[0].wn[0],
                        SC[i].B[0].wn[1],
                        SC[i].B[0].wn[2]);

                fprintf(latlngFiles[i], "%lf %lf %lf\n",  unixTime,
                        latDeg, lngDeg);
            }
        }
    }

    if (CleanUpFlag){
        for (i = 0; i < Nsc; i++) {
            if (bodyAxisFiles[i]) fclose(bodyAxisFiles[i]);
            if (pVecFiles[i])     fclose(pVecFiles[i]);
            if (wbnFiles[i])      fclose(wbnFiles[i]);
            if (latlngFiles[i])   fclose(latlngFiles[i]);
        }
    }
}
