#ifndef SERVICE_ALG_H
#define SERVICE_ALG_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PointingOrientationType {
    long Init;
    struct SCType *S;
    /*~ Parameters ~*/
    double kw[3];
    double ka[3];

    /*~ Internal Variables ~*/
    long pointInit;
    double pVecN[3];
    double wrn[3];
}PointingOrientationType;
PointingOrientationType * SC2PointingOrientation(struct SCType *S);

void EasySunMode(struct SCType *S);
void EasyLvlhMode(struct SCType *S);
void NadirMode(struct SCType *S);
void NadirSunMode(struct SCType *S);
void PointOrientation(struct SCType *S);
void ThrLvlhMode(struct SCType *S);

#ifdef __cplusplus
}
#endif

#endif // SERVICE_ALG_H
