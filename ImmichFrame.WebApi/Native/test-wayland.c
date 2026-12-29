/* Short visible GPU animation check; returns to the slideshow when it exits. */
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/resource.h>
#include "display.c"
static void pattern(const char *path,int w,int h) {
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_RGBA32);
    assert(s);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
        Uint32 *pixel=(Uint32*)((char*)s->pixels+y*s->pitch)+x;
        *pixel=SDL_MapRGB(s->format,(x/40)%2 ? 255 : 40,(y/40)%2 ? 220 : 30,(x+y)%255);
    }
    assert(SDL_SaveBMP(s,path)==0); SDL_FreeSurface(s);
}
int main(void) {
    setvbuf(stdout,NULL,_IOLBF,0);
    assert(frame_open(800,600)==0);
    SDL_RendererInfo info; assert(SDL_GetRendererInfo(renderer,&info)==0);
    assert(strcmp(info.name,"opengles2")==0);
    char landscape[128],portrait[128];
    snprintf(landscape,sizeof(landscape),"/dev/shm/native-landscape-%d.bmp",getpid());
    snprintf(portrait,sizeof(portrait),"/dev/shm/native-portrait-%d.bmp",getpid());
    pattern(landscape,1000,750); pattern(portrait,400,900);
    for(int mode=0;mode<4;mode++) {
        frame_effects(1,3,mode&1,mode&2);
        assert(frame_photo(mode&1 ? portrait : landscape,mode&1)==0);
        frame_metadata("29 December 2026","Animation test");
        Uint64 start=SDL_GetTicks64(); double draw_ms=0; unsigned frames=0;
        while(SDL_GetTicks64()-start<3500) {
            Uint64 began=SDL_GetPerformanceCounter();
            assert(frame_draw("12:34  Tue 29 Dec",mode&1)==0);
            double elapsed=(SDL_GetPerformanceCounter()-began)*1000.0/SDL_GetPerformanceFrequency();
            draw_ms+=elapsed; frames++;
            if(elapsed<50)SDL_Delay((Uint32)(50-elapsed));
        }
        printf("zoom=%d pan=%d: %.1f ms/draw, %.1f fps\n",!!(mode&1),!!(mode&2),draw_ms/frames,frames*1000.0/(SDL_GetTicks64()-start));
    }
    struct rusage usage; getrusage(RUSAGE_SELF,&usage);
    printf("peak RSS: %ld KiB\n",usage.ru_maxrss);
    frame_close(); unlink(landscape); unlink(portrait);
    return 0;
}
