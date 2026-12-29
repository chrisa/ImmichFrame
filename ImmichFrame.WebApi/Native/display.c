/* Small Wayland display bridge. All calls run on the renderer's owning thread. */
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <math.h>
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *photo, *background;
static TTF_Font *font, *clock_font, *info_font;
static char *photo_date, *photo_location;
void frame_metadata(const char *date, const char *location) {
    SDL_free(photo_date); SDL_free(photo_location);
    photo_date=SDL_strdup(date); photo_location=SDL_strdup(location);
}
static int width, height, pw, ph;
static SDL_Texture *previous_photo, *previous_background;
static int previous_pw, previous_ph, previous_fill, current_fill;
static char *previous_date, *previous_location;
static double transition_seconds, interval_seconds=20, fade_seconds;
static double photo_started, previous_progress;
static Uint64 transition_started;
static int zoom_enabled, pan_enabled, zoom_in, pan_direction;
static int previous_zoom_in, previous_pan_direction, transition_pending, motion_finished;
static unsigned random_state;
static double seconds_now(void) { return SDL_GetTicks64()/1000.0; }
static double motion_progress(double now) {
    return CLAMP((now-photo_started)/interval_seconds,0.0,1.0);
}
static void clear_previous(void) {
    if(previous_photo)SDL_DestroyTexture(previous_photo);
    if(previous_background)SDL_DestroyTexture(previous_background);
    previous_photo=NULL; previous_background=NULL;
    SDL_free(previous_date); SDL_free(previous_location);
    previous_date=NULL; previous_location=NULL;
}
/* Settings remain live; timing is captured when the new photo is presented. */
int frame_effects(double duration, double interval, int zoom, int pan) {
    interval=isfinite(interval) ? MAX(1.0,interval) : 20;
    duration=isfinite(duration) ? CLAMP(duration,0.0,interval) : 0;
    int changed=zoom_enabled!=zoom || pan_enabled!=pan ||
        transition_seconds!=duration || interval_seconds!=interval;
    if(zoom_enabled!=zoom || pan_enabled!=pan)motion_finished=0;
    transition_seconds=duration; interval_seconds=interval;
    zoom_enabled=zoom; pan_enabled=pan;
    return changed;
}
int frame_animation_active(void) {
    return photo && (transition_pending || previous_photo ||
        ((zoom_enabled || pan_enabled) && !motion_finished));
}
const char *frame_error(void) { return SDL_GetError(); }
int frame_open(int w, int h) {
    width=w; height=h;
    if(SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) return -1;
    window=SDL_CreateWindow("ImmichFrame",0,0,w,h,SDL_WINDOW_FULLSCREEN);
    if(!window) return -1;
    // Animated scaling is too expensive on the A10 CPU. Use its GLES2 GPU
    // through SDL, retaining the software path for headless/unsupported hosts.
    for(int i=0;i<SDL_GetNumRenderDrivers();i++) {
        SDL_RendererInfo info;
        if(SDL_GetRenderDriverInfo(i,&info)==0 && SDL_strcmp(info.name,"opengles2")==0) {
            renderer=SDL_CreateRenderer(window,i,SDL_RENDERER_ACCELERATED);
            break;
        }
    }
    if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer) return -1;
    SDL_RendererInfo info;
    if(SDL_GetRendererInfo(renderer,&info)==0) {
        SDL_Log("ImmichFrame renderer: %s",info.name);
        if(SDL_strcmp(info.name,"opengles2")==0) {
            typedef const unsigned char *(*GetString)(unsigned int);
            GetString get_string=(GetString)SDL_GL_GetProcAddress("glGetString");
            const unsigned char *name=get_string ? get_string(0x1F01) : NULL;
            if(name)SDL_Log("ImmichFrame GL renderer: %s",name);
        }
    }
    font=TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",24);
    clock_font=TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",56);
    info_font=TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",20);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    SDL_ShowCursor(SDL_DISABLE);
    return 0;
}
static SDL_Texture *texture_from_pixbuf(GdkPixbuf *p) {
    int channels=gdk_pixbuf_get_n_channels(p);
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(gdk_pixbuf_get_pixels(p),
        gdk_pixbuf_get_width(p),gdk_pixbuf_get_height(p),channels*8,
        gdk_pixbuf_get_rowstride(p),channels==4 ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24);
    SDL_Texture *t=s ? SDL_CreateTextureFromSurface(renderer,s) : NULL;
    if(s)SDL_FreeSurface(s);
    return t;
}
/* Build a smooth, image-coloured backdrop once per photo. The tiny working
 * image intentionally removes detail, similar to the web client's thumbhash. */
static SDL_Texture *make_background(GdkPixbuf *p) {
    GdkPixbuf *small=gdk_pixbuf_scale_simple(p,32,24,GDK_INTERP_BILINEAR);
    if(!small)return NULL;
    for(int pass=0;pass<4;pass++) {
        GdkPixbuf *copy=gdk_pixbuf_copy(small);
        if(!copy){g_object_unref(small);return NULL;}
        int n=gdk_pixbuf_get_n_channels(small), stride=gdk_pixbuf_get_rowstride(small);
        guchar *src=gdk_pixbuf_get_pixels(copy),*dst=gdk_pixbuf_get_pixels(small);
        for(int y=0;y<24;y++)for(int x=0;x<32;x++)for(int c=0;c<n;c++) {
            unsigned sum=0;
            for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++)
                sum+=src[CLAMP(y+dy,0,23)*stride+CLAMP(x+dx,0,31)*n+c];
            dst[y*stride+x*n+c]=(guchar)(sum/25);
        }
        g_object_unref(copy);
    }
    GdkPixbuf *large=gdk_pixbuf_scale_simple(small,width,height,GDK_INTERP_BILINEAR);
    g_object_unref(small);
    if(!large)return NULL;
    SDL_Texture *t=texture_from_pixbuf(large);
    g_object_unref(large);
    return t;
}
int frame_photo(const char *path, int fill) {
    GError *error=NULL;
    GdkPixbuf *p=gdk_pixbuf_new_from_file_at_scale(path,width,height,TRUE,&error);
    if(!p) { SDL_SetError("Image decode: %s",error ? error->message : "unknown"); if(error)g_error_free(error); return -1; }
    GdkPixbuf *oriented=gdk_pixbuf_apply_embedded_orientation(p);
    g_object_unref(p); p=oriented;
    if(!p) return -1;
    int nw=gdk_pixbuf_get_width(p), nh=gdk_pixbuf_get_height(p);
    SDL_Texture *next=texture_from_pixbuf(p);
    SDL_Texture *back=next ? make_background(p) : NULL;
    g_object_unref(p);
    if(!next || !back) {
        if(next)SDL_DestroyTexture(next);
        if(back)SDL_DestroyTexture(back);
        return -1;
    }
    clear_previous();
    previous_photo=photo; previous_background=background;
    previous_pw=pw; previous_ph=ph; previous_fill=current_fill;
    previous_progress=motion_progress(seconds_now());
    previous_zoom_in=zoom_in; previous_pan_direction=pan_direction;
    previous_date=SDL_strdup(photo_date ? photo_date : "");
    previous_location=SDL_strdup(photo_location ? photo_location : "");
    photo=next; background=back; pw=nw; ph=nh; current_fill=fill;
    fade_seconds=previous_photo ? transition_seconds : 0;
    if(!random_state)random_state=(unsigned)SDL_GetPerformanceCounter() | 1;
    random_state=random_state*1664525u+1013904223u;
    zoom_in=(random_state>>16)&1; pan_direction=(random_state>>18)&3;
    transition_pending=1; motion_finished=0;
    return 0;
}
static void draw_text(TTF_Font *face, const char *text, int x, int y) {
    if(!face || !text || !*text)return;
    SDL_Color white={255,255,255,255};
    SDL_Surface *s=TTF_RenderUTF8_Blended(face,text,white);
    if(!s)return;
    SDL_Texture *t=SDL_CreateTextureFromSurface(renderer,s);
    if(t) {
        // Layered shadow keeps text readable without an opaque rectangle.
        SDL_SetTextureColorMod(t,0,0,0);
        for(int offset=4;offset>=1;offset--) {
            SDL_SetTextureAlphaMod(t,80);
            SDL_Rect shadow={x+offset,y+offset,s->w,s->h};
            SDL_RenderCopy(renderer,t,NULL,&shadow);
        }
        SDL_SetTextureColorMod(t,255,255,255); SDL_SetTextureAlphaMod(t,255);
        SDL_Rect d={x,y,s->w,s->h}; SDL_RenderCopy(renderer,t,NULL,&d);
        SDL_DestroyTexture(t);
    }
    SDL_FreeSurface(s);
}
static void draw_info(const char *text, int y) {
    if(!info_font || !text || !*text)return;
    GString *line=g_string_new(text);
    int w=0,h=0,limit=width*2/5;
    TTF_SizeUTF8(info_font,line->str,&w,&h);
    if(w>limit) {
        while(line->len) {
            char *previous=g_utf8_find_prev_char(line->str,line->str+line->len);
            if(!previous)break;
            g_string_truncate(line,(gsize)(previous-line->str));
            char *candidate=g_strconcat(line->str,"…",NULL);
            TTF_SizeUTF8(info_font,candidate,&w,&h);
            g_free(candidate);
            if(w<=limit)break;
        }
        g_string_append(line,"…");
    }
    TTF_SizeUTF8(info_font,line->str,&w,&h);
    draw_text(info_font,line->str,width-18-w,y);
    g_string_free(line,TRUE);
}
/* Fit/fill remains the base transform. Motion is bounded so fill never
 * reveals empty edges; fit keeps the blurred backdrop behind the moving image. */
static void draw_scene(SDL_Texture *image, SDL_Texture *back, int iw, int ih,
                       int fill, double progress, int inward, int direction) {
    if(back && !fill)SDL_RenderCopy(renderer,back,NULL,NULL);
    if(!image)return;
    double ease=pan_enabled ? progress*progress*(3-2*progress) :
        1-(1-progress)*(1-progress)*(1-progress);
    double low=pan_enabled ? 1.15 : 1.0, high=pan_enabled ? 1.35 : 1.3;
    double zoom=zoom_enabled ? (inward ? low+(high-low)*ease : high-(high-low)*ease) :
        (pan_enabled ? 1.1 : 1.0);
    double x=(double)width/iw,y=(double)height/ih;
    double scale=(fill ? MAX(x,y) : MIN(x,y))*zoom;
    double w=iw*scale,h=ih*scale,dx=0,dy=0;
    if(pan_enabled) {
        double travel=2*ease-1;
        double ax=fill ? MIN(width*0.04,MAX(0,(w-width)/2)) : width*0.04;
        double ay=fill ? MIN(height*0.04,MAX(0,(h-height)/2)) : height*0.04;
        if(direction<2)dx=(direction==0 ? -1 : 1)*travel*ax;
        else dy=(direction==2 ? -1 : 1)*travel*ay;
    }
    SDL_FRect d={(float)((width-w)/2+dx),(float)((height-h)/2+dy),(float)w,(float)h};
    SDL_RenderCopyF(renderer,image,NULL,&d);
}
int frame_draw(const char *text, int fill) {
    SDL_Event event;
    while(SDL_PollEvent(&event)) if(event.type==SDL_QUIT) return 1;
    double now=seconds_now();
    if(transition_pending) {
        transition_started=SDL_GetTicks64();
        photo_started=now+fade_seconds/2;
        transition_pending=0;
    }
    double phase=fade_seconds>0 ? (SDL_GetTicks64()-transition_started)/(fade_seconds*1000) : 1;
    if(phase>=1)clear_previous();
    int outgoing=previous_photo && phase<0.5;
    double progress=motion_progress(now);
    if(progress>=1)motion_finished=1;
    current_fill=fill;
    SDL_SetRenderDrawColor(renderer,0,0,0,255); SDL_RenderClear(renderer);
    if(outgoing)draw_scene(previous_photo,previous_background,previous_pw,previous_ph,
        previous_fill,previous_progress,previous_zoom_in,previous_pan_direction);
    else draw_scene(photo,background,pw,ph,fill,progress,zoom_in,pan_direction);
    int info_h=info_font ? TTF_FontHeight(info_font) : 24;
    int info_y=height-18-info_h;
    const char *location=outgoing ? previous_location : photo_location;
    const char *date_text=outgoing ? previous_date : photo_date;
    if(location && *location) { draw_info(location,info_y); info_y-=info_h+5; }
    draw_info(date_text,info_y);
    if(previous_photo && phase<1) {
        // Web ImmichFrame fades out, then fades in. The clock stays stationary.
        double darkness=phase<0.5 ? phase*2 : (1-phase)*2;
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer,0,0,0,(Uint8)(255*CLAMP(darkness,0,1)));
        SDL_RenderFillRect(renderer,NULL);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);
    }
    if(text && *text) {
        // Current managed interface sends "HH:mm  ddd d MMM".
        const char *date=SDL_strstr(text,"  ");
        if(date && (size_t)(date-text)<64) {
            char time[64]; size_t length=(size_t)(date-text);
            SDL_memcpy(time,text,length);time[length]='\0';
            int time_h=clock_font ? TTF_FontHeight(clock_font) : 64;
            int date_h=font ? TTF_FontHeight(font) : 28;
            int time_y=height-18-time_h;
            draw_text(font,date+2,20,time_y-date_h-4);
            draw_text(clock_font,time,16,time_y);
        } else draw_text(font,text,20,height-48);
    }
    SDL_RenderPresent(renderer); return 0;
}
void frame_close(void) {
    clear_previous();
    if(photo)SDL_DestroyTexture(photo);
    if(background)SDL_DestroyTexture(background);
    if(font)TTF_CloseFont(font);
    if(clock_font)TTF_CloseFont(clock_font);
    if(info_font)TTF_CloseFont(info_font);
    SDL_free(photo_date); SDL_free(photo_location);
    photo_date=NULL; photo_location=NULL; info_font=NULL;
    if(renderer)SDL_DestroyRenderer(renderer);
    if(window)SDL_DestroyWindow(window);
    photo=NULL; background=NULL; font=NULL; clock_font=NULL; renderer=NULL; window=NULL;
    transition_pending=0; motion_finished=0;
    TTF_Quit(); SDL_Quit();
}
