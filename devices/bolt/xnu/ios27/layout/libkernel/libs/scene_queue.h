// Only the guest queue callback can advance scene state in this workload.
// Synthetic input is sent in small batches. Each notification gets its own
// turn of the relocated GSEventRun loop, including the two intentional duplicates.
#ifdef LAB_ROOT_LAYOUT
#include "root_layout.h"
#ifdef LAB_ROOT_INIT
#include "root_init.h"
#endif
#endif
extern void lab_scene_post(unsigned);
extern unsigned lab_scene_receive(void);
static struct {
    Visibility window;
    uint64_t first;
    unsigned received,transitions,duplicates;
    SceneEvent last;
} lifecycle;

static int lifecycle_begin(void) {
    REQUIRE(ws.updates==2 && ws.key==&ws.window);
    lifecycle=(typeof(lifecycle)){.window={.scene=ws.window.scene,.display=kit.runs==4 && lab_display_owner}};
    if(lifecycle.window.display) REQUIRE(lab_window_open());
    lab_scene_post(WillEnterForeground);
    lab_scene_post(DidBecomeActive);
    lab_scene_post(DidBecomeActive);
    return 1;
}

static int lifecycle_dispatch(SceneEvent event) {
    Visibility *v=&lifecycle.window;
    if(lifecycle.received && event==lifecycle.last) {
        lifecycle.duplicates++;
        return 1;
    }
    REQUIRE(scene_event(v,event));
    lifecycle.transitions++;
    lifecycle.last=event;
    uint64_t paused;
    switch(event) {
    case DidBecomeActive:
#ifdef LAB_ROOT_LAYOUT
        if(v->display && !v->next) REQUIRE(root_probe());
#endif
        REQUIRE(scene_display_if_needed(v));
        if(v->next==1) {
            if(v->display) {
                REQUIRE(lab_window_sample(1,&lifecycle.first));
                say("WINDOW visibility foreground\n");
                lab_visibility_tick();
            }
            lab_scene_post(WillResignActive);
            lab_scene_post(DidEnterBackground);
            lab_scene_post(DidEnterBackground);
        } else if(v->display) {
            REQUIRE(lab_window_sample(2,NULL));
            say("WINDOW visibility resumed\n");
            say("WINDOW owner submitted 2 IOSurface swaps\n");
        }
        break;
    case DidEnterBackground:
        REQUIRE(scene_display_if_needed(v) && v->next==1 && v->deferred==1);
        if(v->display) {
            REQUIRE(lab_window_sample(1,&paused) && paused==lifecycle.first);
            say("WINDOW visibility background\n");
            lab_visibility_tick();
        }
        REQUIRE(scene_display_if_needed(v) && v->next==1 && v->deferred==2);
        if(v->display) REQUIRE(lab_window_sample(1,&paused) && paused==lifecycle.first);
        lab_scene_post(WillEnterForeground);
        lab_scene_post(DidBecomeActive);
        break;
    case WillEnterForeground:
    case WillResignActive:
        break;
    }
    return 1;
}

static int lifecycle_pump(void) {
    static const SceneEvent order[]={WillEnterForeground,DidBecomeActive,DidBecomeActive,
        WillResignActive,DidEnterBackground,DidEnterBackground,WillEnterForeground,DidBecomeActive};
    Visibility before=lifecycle.window;
    unsigned n=lifecycle.received,transitions=lifecycle.transitions,duplicates=lifecycle.duplicates;
    REQUIRE(n<8);
    SceneEvent event=lab_scene_receive();
    REQUIRE(event==order[n]);
    if(before.display) {
        // Inline rows avoid a static pointer table in the freestanding image.
        static const char labels[][36]={
            "WINDOW queue willEnterForeground\n","WINDOW queue didBecomeActive\n",
            "WINDOW queue willResignActive\n","WINDOW queue didEnterBackground\n"
        };
        say(labels[event]);
    }
    REQUIRE(lifecycle_dispatch(event));
    if(n==2 || n==5) {
        REQUIRE(lifecycle.transitions==transitions && lifecycle.duplicates==duplicates+1);
        REQUIRE(lifecycle.window.phase==before.phase && lifecycle.window.next==before.next &&
                lifecycle.window.deferred==before.deferred);
        if(before.display) {
            uint64_t paused;
            REQUIRE(lab_window_sample(1,&paused) && paused==lifecycle.first);
            say("WINDOW queue duplicate ignored\n");
        }
    } else REQUIRE(lifecycle.transitions==transitions+1 && lifecycle.duplicates==duplicates);
    lifecycle.received++;
    return 1;
}

static int lifecycle_complete(void) {
    Visibility *v=&lifecycle.window;
    REQUIRE(lifecycle.received==8 && lifecycle.transitions==6 && lifecycle.duplicates==2);
    REQUIRE(v->phase==Active && v->next==2 && v->deferred==2 && v->scene==&ws.scene);
    lifecycle.window.scene=NULL;
#ifdef LAB_ROOT_INIT
    // Separate from the earlier layout fixture. No fallback after this diagnostic.
    if(v->display) REQUIRE(root_init_boundary());
#endif
    return 1;
}
