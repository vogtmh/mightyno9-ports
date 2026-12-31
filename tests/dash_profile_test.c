#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "player.h"

static void init(Player *p,Level *lv) {
    *lv=(Level){.spawn_count=1};lv->spawns[0][2]=2064;
    player_init(p,lv,NULL,0);p->y=0;p->z=2000;p->grounded=0;
}
/* MN9PlayerPawn.StartDash/DoDash/IsEndDashImpl: 1800 for DashSubtractTime, then -6000/s to 800 until DashTime. */
static void profile(float hz,int held) {
    Player p;Level lv;init(&p,&lv);
    const float dt=1/hz;
    float time=0,distance=0;
    for(int f=0;f<(int)hz;f++) {
        PlayerInput in={.dash_pressed=f==0,.dash_held=held||f==0};
        const float y=p.y,z=p.z;
        player_update(&p,&lv,NULL,&in,dt);
        if(!p.dashing)break;
        time+=dt;distance+=p.y-y;
        assert(p.vz==0 && p.z==z);
        assert(p.vy<=1800 && p.vy>=800);
        if(time<=0.1f+1e-4f)assert(p.vy==1800);
    }
    const float want_time=held?0.4f:0.1f;
    /* Continuous: 0.1*1800 + (1800+800)/2*(1/6) + 800*(0.4-0.1-1/6) = 503.3 */
    const float want_distance=held?503.3f:180.0f;
    assert(fabsf(time-want_time)<=dt+1e-4f);
    assert(fabsf(distance-want_distance)<(held?20:dt*1800+1));
    assert(p.dash_ended && p.redash_lock==0.2f && player_photon(&p));
    printf("%.0f Hz %s: %.3fs, %.0f units\n",hz,held?"held":"released",time,distance);
    player_free(&p);
}
static void air_redash(float hz) {
    Player p;Level lv;init(&p,&lv);const float dt=1/hz;
    PlayerInput in={.dash_pressed=1};
    player_update(&p,&lv,NULL,&in,dt);
    int f=0;
    while(p.dashing && f++<hz) {in=(PlayerInput){0};player_update(&p,&lv,NULL,&in,dt);}
    const float end_z=p.z;
    float since=0;int started=0;
    /* ReDashEnableTimeFall: presses are buffered (DashPrecedeTime) and fire once the 0.2 s lock expires. */
    for(f=0;f<hz && !started;f++) {
        in=(PlayerInput){.dash_pressed=1};
        player_update(&p,&lv,NULL,&in,dt);
        since+=dt;started=p.dash_started;
        if(!started)assert(!p.dashing);
    }
    assert(started && fabsf(since-0.2f)<=dt+1e-4f && p.z<end_z-7.9f);
    player_free(&p);
}
int main(void) {
    const float rates[]={30,60,120,240};
    for(unsigned i=0;i<4;i++){profile(rates[i],1);profile(rates[i],0);air_redash(rates[i]);}
    Player p;Level lv;init(&p,&lv);
    /* Photon material lingers 0.2 s after the dash body is gone. */
    PlayerInput in={.dash_pressed=1};player_update(&p,&lv,NULL,&in,1.0f/60);
    for(int f=0;f<6;f++){in=(PlayerInput){0};player_update(&p,&lv,NULL,&in,1.0f/60);}
    assert(!p.dashing && player_photon(&p));
    for(int f=0;f<13;f++)player_update(&p,&lv,NULL,&in,1.0f/60);
    assert(!player_photon(&p));
    player_free(&p);
    /* Ground: 0.05 s lock; landing shortens a running fall lock (ReDashTimerLandedCheck). */
    const float floor[][4]={{-10000,0,10000,0}};
    lv=(Level){.spawn_count=1,.segments=floor,.segment_count=1};lv.spawns[0][2]=64;
    player_init(&p,&lv,NULL,0);assert(p.grounded);
    in=(PlayerInput){.dash_pressed=1};player_update(&p,&lv,NULL,&in,1.0f/60);
    for(int f=0;f<10;f++){in=(PlayerInput){0};player_update(&p,&lv,NULL,&in,1.0f/60);}
    assert(!p.dashing && p.redash_rate==0.05f);
    p.redash_lock=0.19f;p.redash_rate=0.2f;p.z=1;p.grounded=0;p.vz=-100;
    in=(PlayerInput){0};player_update(&p,&lv,NULL,&in,1.0f/60);
    assert(p.grounded && fabsf(p.redash_lock-(0.05f-(0.2f-(0.19f-1.0f/60))))<1e-4f);
    player_free(&p);
    puts("original dash profile, re-dash timers and material hold passed");return 0;
}
