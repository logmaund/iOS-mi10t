// Borrowed job configuration. Missing, false and conditional values are
// distinct. Keep all service options and unknown policy fields available.
#pragma once
#include "xml.h"
typedef struct {
    Node *root,*label,*program,*args,*services,*events;
    Node *load,*disabled,*keep,*throttle;
} ServiceConfig;
static int optional(Node *v,char kind) { return !v || v->type==kind; }
static int text_node(Node *v) {
    if(!v || v->type!='s' || !v->value) return 0;
    for(unsigned i=0;i<v->value;i++) if(!v->bytes[i] || v->bytes[i]>=128) return 0;
    return 1;
}
static int service_config(Tree *t,ServiceConfig *out) {
    Node *root=t->nodes;
    if(!t->used || root->type!='m') return 0;
    Node *label=field(root,"Label"),*args=field(root,"ProgramArguments");
    Node *program=field(root,"Program"),*services=field(root,"MachServices");
    Node *load=field(root,"RunAtLoad"),*disable=field(root,"Disabled");
    Node *keep=field(root,"KeepAlive"),*interval=field(root,"ThrottleInterval");
    Node *events=field(root,"LaunchEvents");
    if(!text_node(label) || !optional(args,'a') || !optional(services,'m') ||
       !optional(events,'m') || !optional(load,'b') ||
       !(optional(disable,'b') || optional(disable,'m')) ||
       !(optional(keep,'b') || optional(keep,'m')) ||
       !(optional(interval,'i') || optional(interval,'s'))) return 0;
    if(args) {
        if(!args->value && !program) return 0;
        for(Node *v=args+1;v<args->end;v=v->end) if(v->type!='s') return 0;
        if(!program) program=args+1;
    }
    if(!text_node(program) || program->bytes[0]!='/') return 0;
    if(services) for(Node *name=services+1;name<services->end;name=(name+1)->end) {
        char type=(name+1)->type;
        if(!text_node(name) || !(type=='b' || type=='m' || type=='i' || type=='s')) return 0;
    }
    out->root=root; out->label=label; out->program=program; out->args=args;
    out->services=services; out->load=load; out->disabled=disable;
    out->keep=keep; out->throttle=interval; out->events=events;
    return 1;
}
