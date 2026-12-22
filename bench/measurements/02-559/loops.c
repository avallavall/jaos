#define _POSIX_C_SOURCE 200809L
#include "../src/vec.c"
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
static double now(void){LARGE_INTEGER f,c;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&c);return (double)c.QuadPart/(double)f.QuadPart;}
#else
#include <time.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+1e-9*t.tv_nsec;}
#endif
enum{N=8192,R=2000};
static double rnd(void){static uint64_t s=88172645463325252ull;s^=s<<13;s^=s>>7;s^=s<<17;return (double)(s>>12)/4503599627370496.0;}
#define T(name,call) do{double best_=1e9;for(int q=0;q<5;q++){double t=now();for(int r=0;r<R/5;r++){call;}t=now()-t;if(t<best_)best_=t;}printf(" %s %.2f",name,best_/(R/5)/N*1e9);}while(0)
int main(void){
 double *a=malloc(N*8),*b=malloc(N*8),*c=malloc(N*8),*d=malloc(N*8),*e=malloc(N*8);uint64_t *bits=calloc(N/64+1,8);double sink=0;
 for(int i=0;i<N;i++){a[i]=rnd();b[i]=0.1+rnd();c[i]=rnd()-0.5;d[i]=2+rnd();e[i]=1+rnd();}
 printf("align %d %d %d |",(int)((uintptr_t)a%64),(int)((uintptr_t)b%64),(int)((uintptr_t)c%64));
#define BOTH(n,...) T(#n "-p",jm_vec_##n##_plain(__VA_ARGS__));T("w",jm_vec_##n##_wide(__VA_ARGS__));printf(" |")
#define SB(n,...) T(#n "-p",sink+=(double)jm_vec_##n##_plain(__VA_ARGS__));T("w",sink+=(double)jm_vec_##n##_wide(__VA_ARGS__));printf(" |")
 jm_var_status *st=malloc(N*sizeof *st);double *lo=malloc(N*8),*up=malloc(N*8),*al=malloc(N*8),*al2=malloc(N*8);int64_t *cd=malloc(N*8);
 for(int i=0;i<N;i++){double r=rnd();st[i]=r<0.3?JM_BASIC:r<0.9?JM_AT_LOWER:JM_AT_UPPER;lo[i]=0;up[i]=rnd()<0.2?0:INFINITY;al[i]=rnd()-0.5;al2[i]=rnd()<0.1?rnd()-0.5:0;d[i]=st[i]==JM_AT_LOWER?rnd():st[i]==JM_AT_UPPER?-rnd():0;c[i]=rnd();e[i]=0;}
 jm_vec_vars X={N,st,lo,up,d,c,e};double *n1=malloc(N*8),*d1=malloc(N*8),*r1=malloc(N*8);jm_vec_cands O={cd,n1,d1,r1};
 double *volatile A=al,*volatile A2=al2;
 SB(admit,&X,A,1e-9,false,&O);printf("sparse");SB(admit,&X,A2,1e-9,false,&O);BOTH(duals,&X,A,1e-300,true);printf("noshift");BOTH(duals,&X,A,1e-300,false);
 printf(" %d\n",sink>1e300);return 0;}
