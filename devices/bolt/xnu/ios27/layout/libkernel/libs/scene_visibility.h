// A guest scene event adapter. The existing two queued updates belong to
// the same key window throughout. Resigning active never detaches its surface.
extern void lab_visibility_tick(void);
extern int lab_window_sample(unsigned,uint64_t *);

typedef enum { Detached,Inactive,Active,Background } ScenePhase;
typedef enum { WillEnterForeground,DidBecomeActive,WillResignActive,DidEnterBackground } SceneEvent;
typedef struct {
    WSScene *scene;
    ScenePhase phase;
    unsigned next,deferred;
    bool display;
} Visibility;

static int scene_event(Visibility *v,SceneEvent event) {
    REQUIRE(v->scene==ws.window.scene && ws.attached && ws.shown && ws.key==&ws.window);
    REQUIRE(ws.binder.holder==v->scene && coords.space.weak==v->scene);
    switch(event) {
    case WillEnterForeground:
        REQUIRE(v->phase==Detached || v->phase==Background);
        v->phase=Inactive;
        break;
    case DidBecomeActive:
        REQUIRE(v->phase==Inactive);
        v->phase=Active;
        break;
    case WillResignActive:
        REQUIRE(v->phase==Active);
        v->phase=Inactive;
        break;
    case DidEnterBackground:
        REQUIRE(v->phase==Inactive);
        v->phase=Background;
        break;
    }
    return 1;
}
static int scene_display_if_needed(Visibility *v) {
    REQUIRE(v->next<ws.updates && ws.window.scene==v->scene);
    if(v->phase!=Active) {
        v->deferred++;
        return 1;
    }
    unsigned step=ws.frames[v->next];
    if(v->display) REQUIRE(lab_window_present(step));
    else REQUIRE(lab_compose(step,ca.orientation,NULL));
    v->next++;
    return 1;
}
#ifdef LAB_SCENE_QUEUE
#include "scene_queue.h"
#else
static int scene_visibility(bool display) {
    Visibility v={.scene=ws.window.scene,.display=display};
    uint64_t first=0,paused=0;
    if(display) REQUIRE(lab_window_open());
    REQUIRE(scene_event(&v,WillEnterForeground) && scene_event(&v,DidBecomeActive));
    REQUIRE(scene_display_if_needed(&v) && v.next==1 && !v.deferred);
    if(display) {
        REQUIRE(lab_window_sample(1,&first));
        say("WINDOW visibility foreground\n");
        lab_visibility_tick();
    }
    REQUIRE(scene_event(&v,WillResignActive) && scene_event(&v,DidEnterBackground));
    REQUIRE(scene_display_if_needed(&v) && v.next==1 && v.deferred==1);
    if(display) {
        REQUIRE(lab_window_sample(1,&paused) && paused==first);
        say("WINDOW visibility background\n");
        lab_visibility_tick();
    }
    REQUIRE(scene_display_if_needed(&v) && v.next==1 && v.deferred==2);
    if(display) REQUIRE(lab_window_sample(1,&paused) && paused==first);
    REQUIRE(scene_event(&v,WillEnterForeground) && scene_event(&v,DidBecomeActive));
    REQUIRE(scene_display_if_needed(&v) && v.next==2 && v.deferred==2);
    if(display) {
        REQUIRE(lab_window_sample(2,NULL));
        say("WINDOW visibility resumed\n");
        say("WINDOW owner submitted 2 IOSurface swaps\n");
    }
    return 1;
}
#endif
