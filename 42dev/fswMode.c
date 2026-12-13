/* Created by Kulakov Aleksandr, russ69@bk.ru
 * This file contains only the attitude mode.
 * This file is compatible with 42.
 * https://github.com/ericstoneking/42
 * But have specific git repo
 * https://github.com/AlexKulov/42shell
 */
#include "42.h"
#include "fswAlg.h"
#include "fswMode.h"
#include "shHeaders.h"

extern void GyroProcessing(struct AcType *AC);
extern void StarTrackerProcessing(struct AcType *AC);
extern void FssProcessing(struct AcType *AC);
extern void MagnetometerProcessing(struct AcType *AC);
extern void WheelProcessing(struct AcType *AC);
extern void GpsProcessing(struct AcType *AC);

typedef struct SunModeCtrlType {
   /*~ Parameters ~*/
   double AngRateGain[3];
   double AngGain[3];

   /*~ Internal Variables ~*/
   long Init;
   double fvb[3];
   double ArgUpr[3];
}SunModeCtrlType;

typedef struct PointingOrientationType {
    long InitPD;
    struct SCType *S;
    /*~ Parameters ~*/
    double omega, dzetta; //=>kw=2Iωζ, ka=Iω²
    double kw[3];
    double ka[3];

    /*~ Internal Variables ~*/
    long pointInit;
    double pVecN[3];
    double wrn[3];
}PointingOrientationType;

PointingOrientationType * SC2PointingOrientation(struct SCType *S);

static struct SunModeCtrlType C = {.Init=1};
/**********************************************************************/
long CustomCmdInterpreter(char CmdLine[512],double *CmdTime)
{
    long NewCmdProcessed = FALSE;
    long Isc;
    char response[80];
    double omega = 0, dzetta = 0;

    long nArg = sscanf(CmdLine,"%lf Set SC[%ld] PD-koef like oscillatory system ωn = %lf Hz, ζ = %lf",
                       CmdTime,&Isc,&omega,&dzetta);
    if (nArg == 4) {
        NewCmdProcessed = TRUE;
        PointingOrientationType * FswPointingOrientationSCi =
        SC2PointingOrientation(&SC[Isc]);
        if( FswPointingOrientationSCi){
            FswPointingOrientationSCi->InitPD  =1;
            FswPointingOrientationSCi->omega = omega;
            FswPointingOrientationSCi->dzetta = dzetta;
            if(SC[Isc].FswTag != POINT_FSW){
                printf("Warning! SC[%ld].FswTag not POINT_FSW/n", Isc);
            }
        }
        else{
            printf("PD-koef not set, FswPointingOrientation[] not init/n");
        }
    }

    return(NewCmdProcessed);
}
/**********************************************************************/
double modeAng[3] = {0}; //degree
/* for one axis mode does matter modeAng[0]
 * for LvlhMode - all angles
 */
void EasySunMode(struct SCType *S){
    /* .. Initialize */
    struct AcType *AC;
    long i;
    AC = &S->AC;
    if (C.Init) {
       C.Init = 0;
       C.fvb[0]=0; C.fvb[1]=0; C.fvb[2]=1;
       for(i=0;i<3;i++)
          FindPDGains(AC->MOI[i][i],0.1,0.7,
                      &C.AngRateGain[i],&C.AngGain[i]);
       /* Chek sensors and actuators */
       if(AC->Nfss == 0 || AC->Ngyro<3){
           printf("EasySunMode: check SC sensors, Nfss=%li, Ngyro=%li\n",
                                              AC->Nfss, AC->Ngyro);
       }
    }

    /* .. Sensor Processing */
    GyroProcessing(AC);
    AC->SunValid = 0; // почему-то он не обнуляется в FssProcessing
    FssProcessing(AC);

    /* .. Control Low Processing */
    VxV(AC->svb,C.fvb,C.ArgUpr);
    for(i=0;i<3;i++)
        AC->Tcmd[i] = -C.AngRateGain[i]*AC->wbn[i]
                      -C.AngGain[i]*C.ArgUpr[i];

    /* .. Actuator Processing */
    WheelProcessing(AC);

    for(i=0;i<3;i++)
        modeAng[i] = 0;
    modeAng[0] = acos(VoV(S->svb,C.fvb))*R2D; //degree
}

/**********************************************************************/
void EasyLvlhMode(struct SCType *S){
      double wln[3],CRN[3][3];
      double qrn[4],qbr[4];
      double Herr[3],HxB[3];
      long i;
      struct AcType *AC;
      struct AcThreeAxisCtrlType *C;

      AC = &S->AC;
      struct CmdType *Cmd = &AC->Cmd;
      C = &AC->ThreeAxisCtrl;

      if (C->Init) {
         C->Init = 0;
         for(i=0;i<3;i++) {
            FindPDGains(AC->MOI[i][i],0.1,0.7,
                        &C->Kr[i],&C->Kp[i]);
            C->Hwcmd[i] = 0.0;
         }
         C->Kunl = 1.0E6;

         Cmd->qrl[0] = 0; Cmd->qrl[1] = 0;
         Cmd->qrl[2] = 0; Cmd->qrl[3] = 1;

         /* Chek sensors and actuators */
         if(AC->Nst == 0 || AC->Ngps==0 || AC->Ngyro<3){
             printf("EasyLvlhMode: check SC sensors, Nst=%li, Ngps=%li, Ngyro=%li\n",
                                                 AC->Nst, AC->Ngps, AC->Ngyro);
         }
         if(AC->Nmtb > 0 && AC->Nmtb != 3){
             printf("EasyLvlhMode: check MTBs, Nmtb=%li\n", AC->Nmtb);
         }
      }
      /* .. Sensor Processing */
      GyroProcessing(AC);
      GpsProcessing(AC);
      StarTrackerProcessing(AC);

      /* Find Attitude Command */
      FindCLN(AC->PosN,AC->VelN,CRN,wln);
      C2Q(CRN,qrn);
      /* Add Cmd Ang */
      if(Cmd->Parm == PARM_EULER_ANGLES) {
          double CRL[3][3] = {0};
          A2C(Cmd->RotSeq,Cmd->Ang[0],Cmd->Ang[1],Cmd->Ang[2],CRL);
          if (Cmd->Frame == FRAME_L)
              C2Q(CRL,Cmd->qrl);
          Cmd->Parm = PARM_NONE;
      }

      double qln[4];
      C2Q(CRN,qln);
      QxQ(Cmd->qrl,qln,Cmd->qrn);
      QxV(Cmd->qrn,S->wln,Cmd->wrn);

      /* Form Error Signals */
      QxQT(AC->qbn,Cmd->qrn,qbr);
      RECTIFYQ(qbr);

      double wlb[3]={0,0,0};
      //QxV(S->B[0].qn,wln,wlb);
      QxV(S->B[0].qn,Cmd->wrn,wlb);
      /* PD Control */
      for(i=0;i<3;i++) {
          C->Tcmd[i] = -C->Kr[i]*(AC->wbn[i]-wlb[i])-C->Kp[i]*(2.0*qbr[i]);
          //AC->Whl[i].Tcmd = -C->Tcmd[i];
          AC->Tcmd[i] = C->Tcmd[i];
      }
      WheelProcessing(AC);

      /* Momentum Management */
      if(AC->Nmtb == 3){
          for(i=0;i<3;i++)
             Herr[i] = AC->Whl[i].H - C->Hwcmd[i];
          VxV(Herr,AC->bvb,HxB);
          for(i=0;i<3;i++)
              AC->MTB[i].Mcmd = C->Kunl*HxB[i];
      }
      double angV[3];
      Q2AngleVec(qbr,angV);
      for(i=0;i<3;i++)
          modeAng[i] = angV[i]*R2D;
}
/**********************************************************************/
/*              Warning NadirMode haven't MTB detumbing               */
void NadirMode(struct SCType *S){
    double wln[3],CRN[3][3];
    double qrn[4],qbr[4];
    long i;
    struct AcType *AC;
    struct AcCfsCtrlType *C;

    AC = &S->AC;
    C = &AC->CfsCtrl;

    if (C->Init) {
        C->Init = 0;
        for(i=0;i<3;i++) {
            FindPDGains(AC->MOI[i][i],0.1,0.7,
                        &C->Kr[i],&C->Kp[i]);
        }
        C->Kunl = 1.0E6;
        /* Chek sensors and actuators */
        if(AC->Nst == 0 || AC->Ngps==0 || AC->Ngyro<3){
            printf("NadirMode: check SC sensors, Nst=%li, Ngps=%li, Ngyro=%li\n",
                   AC->Nst, AC->Ngps, AC->Ngyro);
        }
    }
    /* .. Sensor Processing */
    GyroProcessing(AC);
    GpsProcessing(AC);
    StarTrackerProcessing(AC);

    /* Find Attitude Command */
    FindCLN(AC->PosN,AC->VelN,CRN,wln);
    C2Q(CRN,qrn);

    /* Form Error Signals */
    QxQT(AC->qbn,qrn,qbr);
    RECTIFYQ(qbr);
    double PosB[3];
    QxV(AC->qbn,AC->PosN,PosB);
    UNITV(PosB);
    double wlb[3];
    QxV(AC->qbn,wln,wlb);

    /* .. Control Low Processing */
    double genAxis[3] = {0,0,-1};
    double ArgUpr[3];
    VxV(PosB,genAxis,ArgUpr);
    for(i=0;i<3;i++)
        AC->Tcmd[i] = -C->Kr[i]*(AC->wbn[i]-wlb[i])
                      -C->Kp[i]*ArgUpr[i];

    /* .. Actuator Processing */
    WheelProcessing(AC);
    for(i=0;i<3;i++)
        modeAng[i] = 0;
    modeAng[0] = acos(VoV(PosB,genAxis))*R2D; //degree
}
/**********************************************************************/
double tauSunMin = 0;
static void formDCM(double m[3][3], double x[3],
                    double y[3], double z[3]){
    m[0][0] = x[0]; m[0][1] = x[1]; m[0][2] = x[2];
    m[1][0] = y[0]; m[1][1] = y[1]; m[1][2] = y[2];
    m[2][0] = z[0]; m[2][1] = z[1]; m[2][2] = z[2];

}

static double angleBetween(double q1[4], double q2[4]) {
    double dq[4];
    QxQT(q1, q2, dq);
    UNITQ(dq);
    // Scalar part of quat
    double halfCos = Limit(dq[3], -1.0, 1.0);
    // Ang by rad
    return 2.0 * acos(halfCos);
}

/* .. a1, a2 must have normalize */
/* .. Set support frame          */
static void createFrame(double a1[3], double a2[3], double dcm[3][3]){
    double b[3] = {0};
    VxV(a2, a1, b);
    UNITV(b);
    double c[3] = {0};
    VxV(a1, b, c);
    UNITV(c);
    formDCM(dcm, a1, b, c);
}
static void sunNadirDCM(double PosN[3], double svn[3], double SunNDCM[3][3]){
    double earthVec[3] = {0};
    CopyUnitV(PosN, earthVec);

    /* We project the Sun onto a plane perpendicular to earthVec */
    double dot = VoV(earthVec, svn);
    double sunVec[3];
    for(long i=0;i<3;i++)
        sunVec[i] = svn[i] - dot * earthVec[i];

    /* We normalize - this will be the Z axis (target direction of the panel) */
    UNITV(sunVec);

    /* The X axis complements the right three */
    double xAxis[3] = {0};
    VxV(earthVec, sunVec, xAxis);  // X = Y × Z
    UNITV(xAxis);

    /* Rotation matrix from the ISC to the solar-nadir SC:
   X - additional axle
   Y - nadir (fixed)
   Z - Sun projection (optimal for the panel) */
    formDCM(SunNDCM, xAxis, earthVec, sunVec);
}

void NadirSunMode(struct SCType *S){
    double wln[3],CRN[3][3];
    double qrn[4],qbr[4];
    long i;
    struct AcType *AC;
    struct AcThreeAxisCtrlType *C;

    AC = &S->AC;
    C = &AC->ThreeAxisCtrl;

    static double DSW[3][3];
    static double amax = 0.01; // Max ang accel
    static double vmax = 10; // Max ang rate
    static double worb;
    static long isSimpleCtrl = 1;
    static long isPredictiveCtrl;
    if (C->Init) {
        C->Init = 0;
        for(i=0;i<3;i++) {
            FindPDGains(AC->MOI[i][i],0.1,0.7,
                        &C->Kr[i],&C->Kp[i]);
        }
        /* Finde perpendicular to orbit */
        FindCLN(S->PosN,S->VelN,CRN,wln);
        worb = UNITV(wln);
        createFrame(wln, S->svn, DSW);

        amax = AC->Whl[1].Tmax/AC->MOI[1][1];
        vmax = 10.0 * D2R;
        /* Calculate possible max rate */
        double betta = acos(VoV(S->svn, wln));
        double wPeak = worb * tan(betta);
        if(fabs(wPeak)>vmax){//then use Predictive Control
            isPredictiveCtrl = 1;
        }
        /* Chek sensors and actuators */
        if(AC->Nst == 0 || AC->Ngps==0 || AC->Ngyro<3){
            printf("NadirSunMode: check SC sensors, Ngps=%li, Ngyro=%li\n",
                   AC->Ngps, AC->Ngyro);
        }
    }
    /* .. Sensor Processing */
    GyroProcessing(AC);
    GpsProcessing(AC);
    StarTrackerProcessing(AC);
    /* .. Ideal Star tracker */
    for(i=0;i<4;i++)
        AC->qbn[i] = S->B[0].qn[i];

    /* Find Base Attitude Command */
    FindCLN(AC->PosN,AC->VelN,CRN,wln);
    double wlb[3];
    QxV(AC->qbn,wln,wlb);

    double therr[3] = {0};
    double werr[3] = {0};
    for(i=0;i<3;i++)
        werr[i] = AC->wbn[i] - wlb[i];

    /* Find Particular Attitude Command by case*/
    double CSunNadir[3][3] = {0};

    if(isSimpleCtrl){
        sunNadirDCM(AC->PosN, S->svn, CSunNadir);
        C2Q(CSunNadir, qrn);
        /* Form Error Signals */
        QxQT(AC->qbn,qrn,qbr);
        RECTIFYQ(qbr);
        Q2AngleVec(qbr, therr);
        /* .. Control Low Processing */
        for(i=0;i<3;i++){
            AC->Tcmd[i] = -C->Kr[i]*werr[i]
                          -C->Kp[i]*therr[i];
        }
    }

    if(isPredictiveCtrl){
        /* Find time fo extremal angle */
        double R0[3] = {0};
        MxV(DSW, AC->PosN, R0);
        double alfa = atan2(R0[2], R0[1]);
        tauSunMin = (M_PI_2 - alfa)/worb;
        static double tauTurn;
        static double predQbr[4] = {0, 0, 0, 1};
        if(fabs(tauSunMin)<tauTurn){
            /* Forming predictive return by 180 */
            if(fabs(tauSunMin)<tauTurn){
                /* propagation of PosN for set time */
                worb = UNITV(wln);
                double fi = 0;
                if(tauSunMin>0)
                    fi = worb*(2*tauTurn - tauSunMin);
                else
                    fi = worb*(tauSunMin+tauTurn);
                double NewPosN[3] = {0};
                SxV(cos(fi), AC->PosN, NewPosN);
                double wxr0[3] = {0};
                VxV(wln, AC->PosN, wxr0);
                SxV(sin(fi), wxr0, wxr0);
                for(i=0;i<3;i++)
                    NewPosN[i] = NewPosN[i] + wxr0[i];

                sunNadirDCM(NewPosN, S->svn, CSunNadir);
                C2Q(CSunNadir, qrn);
                /* Form Error Signals */
                QxQT(AC->qbn,qrn,predQbr);
                RECTIFYQ(predQbr);
            }

            modeAng[2] = angleBetween(predQbr, qbr)*R2D;
            Q2AngleVec(predQbr, therr);

            /* Closed-loop attitude control */
            double wc = 0.05*TwoPi;
            double alpha[3] = {0};
            VectorRampCoastGlide(therr, werr,
                                 wc, amax, vmax,alpha);
            for(i=0;i<3;i++)
                AC->Tcmd[i] = AC->MOI[i][i]*alpha[i];
        }
        else{
            double dw = vmax - fabs(AC->wbn[1]);
            tauTurn = 0.5*(M_PI/vmax + dw*dw/(amax*vmax));
            modeAng[2] = 0;
        }
    }
    /* .. Actuator Processing */
    WheelProcessing(AC);

    /* .. Parameters for plots */
    double b2b[3] = {0,1,0};
    double b2i[3] = {0};
    QTxV(AC->qbn,b2b,b2i);
    double b3b[3] = {0,0,1};
    modeAng[0] = acos(VoV(AC->PosN, b2i))*R2D; //degree
    modeAng[1] = acos(VoV(S->svb, b3b))*R2D; //degree
}

/**********************************************************************/
/**********************************************************************/
/*                    Pointing Orientation                            */
static PointingOrientationType * FswPointingOrientation = NULL;

void ZeroV(double v[3]){
    v[0] = 0;
    v[1] = 0;
    v[2] = 0;
}

void getGoalVecN(PointingOrientationType * pointMode,
                 double vecFromScToGoalN[3]){
    vecFromScToGoalN[0] = -pointMode->pVecN[0];
    vecFromScToGoalN[1] = -pointMode->pVecN[1];
    vecFromScToGoalN[2] = -pointMode->pVecN[2];
}

long wasInitPointMode(PointingOrientationType * pointMode){
    long Init = pointMode->InitPD && pointMode->pointInit;
    return !Init;
}

PointingOrientationType * SC2PointingOrientation(struct SCType *S){
    for(int i=0;i<Nsc && FswPointingOrientation;i++)
        if(FswPointingOrientation[i].S == S){
            return &FswPointingOrientation[i];
        }
    return NULL;
}

static void earthW2LngLatAlt(double W[3], double *LngDeg,
                 double *LatDeg, double *AltKm){
    double r, rxy;
    r   = sqrt(W[0]*W[0] + W[1]*W[1] + W[2]*W[2]);
    rxy = sqrt(W[0]*W[0] + W[1]*W[1]);

    *LngDeg = atan2(W[1], W[0]) * R2D;   /* R2D = 180/π */
    *LatDeg = atan2(W[2], rxy)  * R2D;
    *AltKm  = (r - World[EARTH].rad)/1000.;
}

void PointOrientation(struct SCType *S)
{
    long i;
    static double mainBodyAxis[3] = {0,0,0};
    static double pVecW[3] = {1,0,0};

    if (!FswPointingOrientation){
         FswPointingOrientation =
            (PointingOrientationType *) calloc(Nsc,sizeof(PointingOrientationType));
        for(int i=0;i<Nsc;i++){
            FswPointingOrientation[i].InitPD = 1;
            FswPointingOrientation[i].pointInit = 1;
            FswPointingOrientation[i].S = &SC[i];
            FswPointingOrientation[i].omega = 0.1;
            FswPointingOrientation[i].dzetta = 0.7;
        }
    }

    PointingOrientationType *
    fswContext = SC2PointingOrientation(S);
    struct AcType *AC = &S->AC;

    if(fswContext->InitPD){
        fswContext->InitPD = 0;
        //init koef PointOrientation or test mode
        for(i=0;i<3;i++){
            FindPDGains(AC->MOI[i][i],
                         fswContext->omega,  fswContext->dzetta,
                        &fswContext->kw[i], &fswContext->ka[i]);
        }
        /* Chek sensors and actuators */
        if(AC->Nst == 0 || AC->Ngps==0 || AC->Ngyro<3){
            printf("PointOrientation: check SC sensors, Nst=%li, Ngps=%li, Ngyro=%li\n",
                   AC->Nst, AC->Ngps, AC->Ngyro);
        }
    }

    struct CmdType *Cmd = &AC->Cmd;
    if(Cmd->Parm == PARM_VECTORS){
        fswContext->pointInit = 1;
    }

    if(fswContext->pointInit){
        fswContext->pointInit = 0;

        if(Cmd->Parm           == PARM_VECTORS &&      Cmd->PriVec.Mode == CMD_TARGET &&
            Cmd->PriVec.TrgType == TARGET_WORLD && MAGV(Cmd->PriVec.W)>0){
            for(i=0;i<3;i++){
                mainBodyAxis[i] = Cmd->PriVec.R[i];
                pVecW[i] = Cmd->PriVec.W[i];
            }
            /*For Elipsoid precision*/
            double LngDeg=0, LatDeg=0, AltKm=0;
            earthW2LngLatAlt(pVecW, &LngDeg, &LatDeg, &AltKm);
            WGS84ToECEF(LatDeg*D2R, LngDeg*D2R, AltKm*1000.0, pVecW);
            Cmd->Parm           = PARM_AXIS_SPIN;
        }
        else{
            printf("Warning! Test PointOrientation to Jayapura!\n");
            //lat = -2.5, lng = 140.71, alt = 1; //Джаяпура
            WGS84ToECEF(-2.5*D2R, 140.71*D2R, 1000.0, pVecW);
            ZeroV(mainBodyAxis);
            mainBodyAxis[1]=1;
        }
    }

    double kw[3] = {fswContext->kw[0],
                    fswContext->kw[1],
                    fswContext->kw[2]};
    double ka[3] = {fswContext->ka[0],
                    fswContext->ka[1],
                    fswContext->ka[2]};
    /* .. Sensor Processing */
    GyroProcessing(AC);
    GpsProcessing(AC);
    StarTrackerProcessing(AC);

    /* Form attitude error signals */
    static long isFeakLvlhForTest = FALSE;
    if(isFeakLvlhForTest){
        ZeroV(pVecW);
    }

    double wref[3] ={0,0,0};
    double dwref[3]={0,0,0};
    double eartPointN[3] = {0};
    //WSG84ToECI(lat, lng, alt, eartPointN);
    VxM(pVecW, World[EARTH].CWN,eartPointN);

    FindNWref(S->PosN, S->VelN, eartPointN, fswContext->pVecN, wref, dwref);
    QxV(S->B[0].qn,wref,fswContext->wrn);//D*wref
    double werr[3];
    for(i=0;i<3;i++)
        werr[i] = AC->wbn[i] - fswContext->wrn[i];

    double tempV[3];
    double wJw[3];
    MxV(AC->MOI,AC->wbn,tempV);
    VxV(AC->wbn,tempV,wJw);
    double Jwexwr[3];
    VxV(werr,fswContext->wrn,tempV);
    MxV(AC->MOI,tempV,Jwexwr);

    double Jdwr[3];
    QxV(S->B[0].qn,dwref,tempV);//D*dwref
    MxV(AC->MOI,tempV,Jdwr);
    double nrxYb[3];
    QxV(S->B[0].qn,fswContext->pVecN,tempV); //D*nref
    //D*nref = -tempV => mainBodyAxis x tempV = nrxYb
    VxV(mainBodyAxis,tempV,nrxYb);

    for(i=0;i<3;i++)
        AC->Tcmd[i] = wJw[i]-Jwexwr[i]+Jdwr[i]-kw[i]*werr[i]-ka[i]*nrxYb[i];

    WheelProcessing(AC);

    for(i=0;i<3;i++)
        modeAng[i] = 0;
    //modeAng[0] = angEarthPointNegAxis(S,eartPointN,fswContext->pVecN) * R2D; //rad
    modeAng[0] = acos(VoV(tempV,mainBodyAxis)) * R2D;
    modeAng[0] = angEarthPointNegAxis(S,eartPointN,mainBodyAxis) * R2D; //rad

    #if 0
    double Herr[3]={0};
    double HxB[3]={0,0,0};
    double Kunl=1.0E6;
    /* Momentum Management */

    for(i=0;i<3;i++) {
        for(int j=0;j<AC->Nwhl;j++)
            Herr[i] += AC->Whl[j].H*AC->Whl[j].Axis[i];
    }

    VxV(Herr,AC->bvb,HxB);
    for(i=0;i<3;i++){
        AC->MTB[i].Mcmd = Kunl*HxB[i];
    }
    #endif
}

/**********************************************************************/
/**********************************************************************/
/*                       Thruster Mode                                */
void ThrLvlhMode(struct SCType *S){
    double wln[3],CRN[3][3];
    double qrn[4],qbr[4];
    long i;
    struct AcType *AC;
    struct AcThreeAxisCtrlType *C;

    AC = &S->AC;
    C = &AC->ThreeAxisCtrl;
    struct CmdType * Cmd = &AC->Cmd;

    if (C->Init) {
        C->Init = 0;
        for(i=0;i<3;i++) {
            C->Kr[i] = AC->MOI[i][i] * 0.55;
            C->Kp[i] = AC->MOI[i][i] * 0.75;
        }

        //C->Kunl = 1.0E6;
        Cmd->qrl[0] = 1; Cmd->qrl[1] = 0;
        Cmd->qrl[2] = 0; Cmd->qrl[3] = 0;
        /* Chek sensors and actuators */
        if(AC->Nst == 0 || AC->Ngps==0 || AC->Ngyro<3){
            printf("ThrLvlhMode: check SC sensors, Nst=%li, Ngps=%li, Ngyro=%li\n",
                   AC->Nst, AC->Ngps, AC->Ngyro);
        }
        if(AC->Nmtb > 0 && AC->Nmtb != 3){
            printf("ThrLvlhMode: check MTBs, Nmtb=%li\n", AC->Nmtb);
        }

    }
    /* .. Sensor Processing */
    GyroProcessing(AC);
    GpsProcessing(AC);
    StarTrackerProcessing(AC);

    /* Find Attitude Command */
    FindCLN(AC->PosN,AC->VelN,CRN,wln);
    C2Q(CRN,qrn);

    /* Form Error Signals */

    double qln[4] = {1,0,0,0};
    if(Cmd->Parm == PARM_EULER_ANGLES) {
        double DC[3][3] = {0};
        A2C(Cmd->RotSeq,Cmd->Ang[0],Cmd->Ang[1],Cmd->Ang[2],DC);
        if (Cmd->Frame == FRAME_L){
            C2Q(DC,Cmd->qrl);
        }
        else{
            Cmd->qrl[0] = 1; Cmd->qrl[1] = 0;
            Cmd->qrl[2] = 0; Cmd->qrl[3] = 0;
        }
        QxQ(Cmd->qrl,qrn, qln);
        QxQT(AC->qbn,qln,qbr);
    }
    else{
        QxQT(AC->qbn,qrn,qbr);
    }
    RECTIFYQ(qbr);

    double wlb[3]={0,0,0};
    QTxV(qbr,wln,wlb);

    /* PD Control */
    static long wasChangePD = 0;
    double therr[3] = {0};
    Q2AngleVec(qbr, therr);
    for(i=0;i<3;i++){
        if(fabs(therr[i]) > 5*D2R){
            break;
        }
    }
    if(i==3 && wasChangePD){
        for(i=0;i<3;i++) {
            C->Kr[i] = AC->MOI[i][i] * 0.55;
        }
        wasChangePD = 0;
    }
    else if(i<3 && !wasChangePD){
        for(i=0;i<3;i++) {
            C->Kr[i] = AC->MOI[i][i] * 5.5;
        }
        wasChangePD = 1;
    }

    for(i=0;i<3;i++) {
        C->Tcmd[i] = -C->Kr[i]*(AC->wbn[i]-wlb[i])-C->Kp[i]*(therr[i]); //2.0*qbr[i]
        AC->Tcmd[i] = C->Tcmd[i];
    }

    ThrProcessing(AC, 0, 4);

    double angV[3];
    Q2AngleVec(qbr,angV);
    for(i=0;i<3;i++)
        modeAng[i] = angV[i]*R2D;
}
