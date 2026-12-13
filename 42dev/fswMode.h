#ifndef SERVICE_ALG_H
#define SERVICE_ALG_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PointingOrientationType PointingOrientationType;
PointingOrientationType * SC2PointingOrientation(struct SCType *S);
void getGoalVecN(PointingOrientationType * pointMode,
                 double vecFromScToGoalN[3]);
long wasInitPointMode(PointingOrientationType * pointMode);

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
