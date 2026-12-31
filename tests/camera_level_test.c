/* Sweep every edge of every exported Tutorial camera volume, including overlaps,
   vertical entrances and both directions. This is a camera audit, not a playthrough. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "viewer.h"

#define MAX_SPEED 1500.0f /* original MN9_CameraProperties.CameraSpeedY */
static unsigned cases, changes, violations;
static float worst;
static int audit;

static void traversal(float dt,float velocity,float height,int direction) {
    Camera c={.tutorial_limits=1};
    float y=direction>0?2200:64900;
    camera_follow(&c,0,y,height,direction,10);
    unsigned frames=0;
    while(y>=2200 && y<=64900) {
        const float before=c.pos[1];
        y+=direction*velocity*dt;
        /* Include vertical oscillation to cross stacked/overlapping volumes. */
        const float z=height+120*sinf(frames*dt*2);
        camera_follow(&c,0,y,z,direction,dt);
        assert(fabsf(c.pos[1]-before)<=MAX_SPEED*dt+0.1f);
        assert(isfinite(c.pos[1]) && isfinite(c.pos[2]));
        frames++;
    }
}

static void crossing(float y0,float z0,float y1,float z1,float dt,int facing) {
    Camera c={.tutorial_limits=1};
    camera_follow(&c,0,y0,z0,facing,10);
    const int previous=c.zone;
    float old[3];memcpy(old,c.pos,sizeof(old));
    camera_follow(&c,0,y1,z1,facing,dt);
    cases++;
    if(previous!=c.zone)changes++;
    const float delta=fabsf(c.pos[1]-old[1]);
    if(delta>worst)worst=delta;
    if(delta>MAX_SPEED*dt+0.05f) {
        if(audit && violations<16)
            printf("jump y %.1f z %.1f -> y %.1f z %.1f, zones %d -> %d: %.1f units in %.5fs\n",
                   y0,z0,y1,z1,previous,c.zone,delta,dt);
        violations++;
    }
    if(!audit) {
        assert(delta<=MAX_SPEED*dt+0.05f);
        const float distance=c.zone==2?PLAY_BOSS_CAMERA_DISTANCE:PLAY_CAMERA_DISTANCE;
        const float zoom_step=(-distance-old[0])*(1.0f-expf(-dt*4.2f));
        assert(fabsf(c.pos[0]-(old[0]+zoom_step))<0.05f);
        assert(c.pos[0]>=-PLAY_BOSS_CAMERA_DISTANCE-0.05f && c.pos[0]<=-PLAY_CAMERA_DISTANCE+0.05f);
        assert(fabsf(c.pitch-PLAY_CAMERA_PITCH)<0.0001f);
    }
}

int main(int argc,char **argv) {
    audit=argc>1 && !strcmp(argv[1],"--audit");
    const float rates[]={30,60,120,240};
    for(unsigned r=0;r<sizeof(rates)/sizeof(rates[0]);r++)
        for(unsigned i=0;i<sizeof(tutorial_camera_zones)/sizeof(tutorial_camera_zones[0]);i++) {
            const float *b=tutorial_camera_zones[i].box;
            for(int sample=0;sample<=16;sample++) {
                const float t=sample/16.0f;
                const float y=b[0]+t*(b[2]-b[0]);
                const float z=b[1]+t*(b[3]-b[1])-64;
                for(int d=-1;d<=1;d+=2)for(int facing=-1;facing<=1;facing+=2) {
                    for(int side=0;side<2;side++) {
                        const float edge=b[side*2];
                        crossing(edge-d,z,edge+d,z,1/rates[r],facing);
                        const float top=b[1+side*2]-64;
                        crossing(y,top-d,y,top+d,1/rates[r],facing);
                    }
                }
            }
        }
    /* With zero elapsed time, changing zones must never teleport the camera. */
    crossing(9560,0,9562,0,0,1);
    crossing(63119,448,63121,448,0,1);
    crossing(63121,448,63119,448,0,-1);
    printf("%u edge samples, %u zone changes, %u speed-bound violations, largest step %.3f\n",
           cases,changes,violations,worst);
    if(!audit) {
        assert(violations==0 && changes>0);
        const float heights[]={-1600,-832,-432,0,384,768,1088};
        for(unsigned r=0;r<sizeof(rates)/sizeof(rates[0]);r++)
            for(unsigned h=0;h<sizeof(heights)/sizeof(heights[0]);h++)
                for(int d=-1;d<=1;d+=2) {
                    traversal(1/rates[r],500,heights[h],d);
                    traversal(1/rates[r],1800,heights[h],d);
                }
        puts("112 whole-length camera traversals passed (walk/dash, both directions, seven heights, four frame rates)");
    }
    return 0;
}