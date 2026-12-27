#pragma once
#include <math.h>

// Screen coordinates increase upwards. Rectangles may be on a secondary
// display with negative origins. Called only with a finite visible frame.
typedef struct {
    double x,y,width,height;
} PYACandidateRect;

static inline double PYAClamp(double x,double low,double high) {
    return fmin(fmax(x,low),fmax(low,high));
}

static inline PYACandidateRect PYAPlaceCandidates(
    PYACandidateRect safe, PYACandidateRect caret, double desiredWidth,
    double previousWidth, double scale) {
    const double gap=6, height=fmin(82,safe.height);
    // Only grow during a composition. The next one starts at natural width.
    double width=fmin(safe.width, fmax(previousWidth,ceil(desiredWidth/8)*8));
    double x=caret.x-15, y=caret.y-gap-height;
    if (!isfinite(caret.x) || !isfinite(caret.y) || !isfinite(caret.height)
        || (caret.width==0 && caret.height==0 && caret.x==0 && caret.y==0)) {
        x=safe.x+(safe.width-width)/2;
        y=safe.y+64;
    } else if (y<safe.y) {
        double above=caret.y+fmax(0,caret.height)+gap;
        if (safe.y+safe.height-above>caret.y-safe.y-gap) y=above;
    }
    scale=fmax(1,scale);
    PYACandidateRect result={
        PYAClamp(round(x*scale)/scale,safe.x,safe.x+safe.width-width),
        PYAClamp(round(y*scale)/scale,safe.y,safe.y+safe.height-height),
        width,height
    };
    return result;
}

// One page per trackpad gesture or ratchet burst. Drop inertial events.
typedef struct {
    double distance,lastEvent,lastPage;
    int fired;
} PYAPageGesture;

static inline int PYAScrollPage(PYAPageGesture *state, double delta, double now,
                                int precise,int began,int inertial) {
    if (inertial || !isfinite(delta) || !isfinite(now)) return 0;
    if (began || now-state->lastEvent>0.22 || now<state->lastEvent) {
        state->distance=0;
        state->fired=0;
    }
    state->lastEvent=now;
    if (precise && state->fired) return 0;
    if (delta*state->distance<0) state->distance=0;
    state->distance+=delta;
    if (fabs(state->distance)<(precise?18.0:0.5)) return 0;
    if (!precise && state->lastPage>0 && now-state->lastPage<0.12) return 0;
    int direction=state->distance>0?1:-1;
    state->distance=0;
    state->fired=1;
    state->lastPage=now;
    return direction;
}
