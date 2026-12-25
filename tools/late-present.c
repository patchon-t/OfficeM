/* หน่วงภาพจาก Vulkan ก่อนถึง X server เหมือน GPU ที่ยังวาดไม่เสร็จ */
#define _GNU_SOURCE
#include <xcb/xcb.h>
#include <xcb/shm.h>
#include <xcb/present.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
static int ms(void){const char*e=getenv("SLOW_MS");return e?atoi(e):0;}
struct a{xcb_connection_t*c;xcb_drawable_t d;xcb_gcontext_t g;uint16_t v[6];int16_t p[4];uint8_t b[3];xcb_shm_seg_t s;uint32_t o,l;void*data;};
static xcb_void_cookie_t(*rs)();static xcb_void_cookie_t(*rp)();
static void*ts(void*x){struct a*a=x;usleep(ms()*1000);rs(a->c,a->d,a->g,a->v[0],a->v[1],a->v[2],a->v[3],a->v[4],a->v[5],a->p[0],a->p[1],a->b[0],a->b[1],a->b[2],a->s,a->o);xcb_flush(a->c);free(a);return 0;}
static void*tp(void*x){struct a*a=x;usleep(ms()*1000);rp(a->c,a->b[1],a->d,a->g,a->v[0],a->v[1],a->p[0],a->p[1],a->b[2],a->b[0],a->l,a->data);xcb_flush(a->c);free(a->data);free(a);return 0;}
static xcb_void_cookie_t go(void*(*f)(void*),struct a*a){xcb_void_cookie_t r={0};pthread_t t;pthread_create(&t,0,f,a);pthread_detach(t);return r;}
xcb_void_cookie_t xcb_shm_put_image(xcb_connection_t*c,xcb_drawable_t d,xcb_gcontext_t g,uint16_t tw,uint16_t th,uint16_t sx,uint16_t sy,uint16_t sw,uint16_t sh,int16_t dx,int16_t dy,uint8_t dep,uint8_t f,uint8_t se,xcb_shm_seg_t s,uint32_t o){
 if(!rs)rs=dlsym(RTLD_NEXT,"xcb_shm_put_image");if(!ms())return rs(c,d,g,tw,th,sx,sy,sw,sh,dx,dy,dep,f,se,s,o);
 struct a*a=calloc(1,sizeof*a);*a=(struct a){c,d,g,{tw,th,sx,sy,sw,sh},{dx,dy},{dep,f,se},s,o};return go(ts,a);}
xcb_void_cookie_t xcb_put_image(xcb_connection_t*c,uint8_t f,xcb_drawable_t d,xcb_gcontext_t g,uint16_t w,uint16_t h,int16_t x,int16_t y,uint8_t lp,uint8_t dep,uint32_t l,const uint8_t*data){
 if(!rp)rp=dlsym(RTLD_NEXT,"xcb_put_image");if(!ms())return rp(c,f,d,g,w,h,x,y,lp,dep,l,data);
 struct a*a=calloc(1,sizeof*a);*a=(struct a){c,d,g,{w,h},{x,y},{dep,f,lp},0,0,l};a->data=malloc(l);memcpy(a->data,data,l);return go(tp,a);}
__attribute__((constructor))static void i(void){if(getenv("SLOW_DBG"))fprintf(stderr,"slow loaded %d\n",ms());}
