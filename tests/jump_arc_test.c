/* Measure real controller jump arcs on a flat floor, independent of animations/camera. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "player.h"

typedef struct { float height, rise, fall, landing_speed; } Arc;
static Arc measure(float hz,int release_frame) {
    const float floor[][4]={{-10000,0,10000,0}};
    Level lv={.spawn_count=1,.segments=floor,.segment_count=1};
    lv.spawns[0][2]=64;
    Player p;player_init(&p,&lv,NULL,0);
    Arc a={0};
    const float dt=1/hz;int peak=0,landed=0;
    for(int f=0;f<(int)(4*hz);f++) {
        const float old_v=p.vz;
        PlayerInput in={.jump_pressed=f==0,.jump_held=release_frame<0||f<release_frame};
        player_update(&p,&lv,NULL,&in,dt);
        if(p.z>a.height){a.height=p.z;peak=f+1;}
        if(f>0&&p.grounded){a.rise=peak*dt;a.fall=(f+1-peak)*dt;a.landing_speed=-old_v;landed=1;break;}
    }
    assert(landed && a.height>0);player_free(&p);return a;
}
int main(int argc,char **argv) {
    const int baseline=argc>1&&!strcmp(argv[1],"--baseline");
    const float rates[]={30,60,120,240};
    for(unsigned i=0;i<4;i++) {
        const float hz=rates[i];
        Arc full=measure(hz,-1),tap=measure(hz,1);
        printf("%.0f Hz full: apex %.2f, rise %.3fs, fall %.3fs, landing speed %.1f; tap apex %.2f\n",
               hz,full.height,full.rise,full.fall,full.landing_speed,tap.height);
        if(!baseline) {
            /* Measured on the original: JumpHeight 1400 at twice the world gravity peaks at 272. */
            const float target=1400*1400/(2*3600.0f);
            assert(fabsf(full.height-target)<2);
            assert(full.fall>=full.rise-1.5f/hz);
            const float expected_fall=sqrtf(2*full.height/3600);
            assert(fabsf(full.fall-expected_fall)<3/hz);
            assert(full.landing_speed>1150 && full.landing_speed<=1300);
            assert(tap.height<full.height*0.4f);
        }
    }
    /* Free fall at the measured gravity, capped at MN9Pawn.TerminalVelocity. */
    const float floor[][4]={{-10000,0,10000,0}};
    Level lv={.spawn_count=1,.segments=floor,.segment_count=1};lv.spawns[0][2]=64;
    Player p;player_init(&p,&lv,NULL,0);p.z=1000;p.grounded=0;
    PlayerInput idle={0};float time=0;
    while(p.z>900){player_update(&p,&lv,NULL,&idle,1.0f/240);time+=1.0f/240;}
    printf("100-unit fall: %.3fs\n",time);
    if(!baseline)assert(fabsf(time-sqrtf(2*100.0f/3600))<2.0f/240);
    p.z=5000;p.vz=-4000;p.grounded=0;
    player_update(&p,&lv,NULL,&idle,1.0f/240);
    if(!baseline)assert(fabsf(p.vz+1300)<0.1f);
    player_free(&p);
    return 0;
}