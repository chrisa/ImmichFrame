/* Headless pixel/lifecycle checks and on-target software-renderer timing. */
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "display.c"
static void pixel(int r, int g, int b) {
    Uint8 rgba[4]; SDL_Rect area={width/2,height/2,1,1};
    assert(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_RGBA32,rgba,4)==0);
    assert(abs(rgba[0]-r)<12 && abs(rgba[1]-g)<12 && abs(rgba[2]-b)<12);
}
static void image(const char *path,int w,int h,int r,int g,int b) {
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
    assert(s); SDL_FillRect(s,NULL,SDL_MapRGB(s->format,r,g,b));
    assert(SDL_SaveBMP(s,path)==0); SDL_FreeSurface(s);
}
int main(void) {
    if(!SDL_getenv("SDL_VIDEODRIVER"))SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    setvbuf(stdout,NULL,_IOLBF,0);
    assert(frame_open(800,600)==0);
    char red[128],blue[128];
    snprintf(red,sizeof(red),"/dev/shm/native-red-%d.bmp",getpid());
    snprintf(blue,sizeof(blue),"/dev/shm/native-blue-%d.bmp",getpid());
    image(red,80,60,255,0,0); image(blue,40,80,0,0,255);
    frame_effects(2,20,0,0);
    assert(frame_photo(red,0)==0); assert(frame_animation_active());
    assert(frame_draw("",0)==0); pixel(255,0,0);
    assert(!frame_animation_active()); // First photo appears immediately.
    frame_metadata("old date","old place");
    assert(frame_photo(blue,0)==0);
    frame_metadata("new date","new place");
    assert(frame_draw("",0)==0); pixel(255,0,0);
    assert(strcmp(previous_date,"old date")==0);
    transition_started=SDL_GetTicks64()-500;
    frame_draw("",0); pixel(127,0,0);
    transition_started=SDL_GetTicks64()-1000;
    frame_draw("",0); pixel(0,0,0);
    transition_started=SDL_GetTicks64()-1500;
    frame_draw("",0); pixel(0,0,127);
    transition_started=SDL_GetTicks64()-2100;
    frame_draw("",0); pixel(0,0,255);
    assert(!previous_photo && !previous_background && !frame_animation_active());
    SDL_Texture *kept=photo;
    assert(frame_photo("/nonexistent-photo",0)!=0 && photo==kept);
    frame_effects(0,20,0,0); assert(frame_photo(red,1)==0);
    frame_draw("",1); pixel(255,0,0); assert(!previous_photo);
    for(int mode=0;mode<4;mode++) {
        frame_effects(0,20,mode&1,mode&2);
        frame_photo(red,1); frame_draw("12:34  Tue 29 Dec",1);
        photo_started=seconds_now()-10;
        Uint64 began=SDL_GetPerformanceCounter();
        for(int i=0;i<40;i++) {
            frame_draw("12:34  Tue 29 Dec",1);
            pixel(255,0,0);
            Uint8 corner[4]; SDL_Rect area={0,0,1,1};
            assert(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_RGBA32,corner,4)==0);
            assert(corner[0]>240); // Fill pan/zoom must never uncover black edges.
        }
        double ms=(SDL_GetPerformanceCounter()-began)*1000.0/SDL_GetPerformanceFrequency()/40;
        printf("zoom=%d pan=%d: %.1f ms/frame (clock included)\n",!!(mode&1),!!(mode&2),ms);
        photo_started=seconds_now()-30; frame_draw("",1);
        assert(!frame_animation_active());
    }
    for(int i=0;i<50;i++) {
        frame_effects(0.01,1,i&1,i&2);
        assert(frame_photo(i&1 ? red : blue,i&1)==0);
        assert(frame_draw("",i&1)==0);
    }
    frame_effects(NAN,1,0,0); assert(transition_seconds==0);
    frame_close(); unlink(red); unlink(blue);
    puts("Pixel, transition, error-retention, motion, and lifecycle checks passed.");
    return 0;
}
