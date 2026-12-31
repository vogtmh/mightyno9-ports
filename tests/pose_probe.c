/* Diagnostic: muzzle positions through the exported buster animation. */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "player.h"

static void call_shot_limit(void) {
    Level level = {.spawn_count = 1};
    Player player;
    player_init(&player, &level, NULL, 0);
    player_set_character(&player, PLAYER_CALL);
    const PlayerInput press = {.shoot_pressed = 1};

    for (int attempt = 1; attempt <= 4; attempt++) {
        player_update(&player, &level, NULL, &press, 1.0f / 60);
        int active = 0;
        for (int i = 0; i < PLAYER_MAX_SHOTS; i++)
            active += player.shots[i].active && player.shots[i].kind == SHOT_BUSTER;
        assert(active == (attempt < 4 ? attempt : 3));
    }

    player_free(&player);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    Character c; char error[256];
    if (character_load(&c,argv[1],error,sizeof(error))) { puts(error); return 1; }
    AnimLayer base={character_clip(&c,"Pl01_Stay"),0,1};
    const float model[12]={1,0,0,0,1,0,0,0,1,0,0,0};
    float skin[128][12], muzzle[3];
    for(int f=0;f<=10;f++) {
        AnimLayer shot={character_clip(&c,"Spw09_ShotNormal"),f/60.0f,0};
        character_pose(&c,&base,&base,1,&shot,1,BONE_SHOT,skin);
        character_socket(&c,"FireL",(const float (*)[12])skin,model,muzzle);
        printf("frame %d muzzle %.2f %.2f %.2f\n",f,muzzle[0],muzzle[1],muzzle[2]);
    }
    Level lv={.spawn_count=1};
    Player p; player_init(&p,&lv,&c,0);
    p.y=500; p.z=200; p.grounded=0;
    p.muzzle[0]=9999; p.muzzle[1]=-9999; p.muzzle[2]=9999;
    PlayerInput in={.shoot_pressed=1,.move=-1};
    player_update(&p,&lv,&c,&in,1.0f/60);
    float current_model[12]; player_model(&p,&lv,current_model);
    character_pose(&c,&p.from,&p.to,p.blend,&p.shot_anim,player_shot_weight(&p),BONE_SHOT,skin);
    character_socket(&c,"FireL",(const float (*)[12])skin,current_model,muzzle);
    assert(p.shots[0].active && !p.shots[0].swept);
    for(int j=0;j<3;j++) assert(fabsf(p.shots[0].pos[j]-muzzle[j])<0.01f);
    assert(p.shots[0].pos[1]<p.y); /* turned shot must not use stale facing */
    assert(p.shots[0].pos[2]>p.z+80); /* raised gun */
    player_free(&p);
    puts("current-frame muzzle regression passed");
    character_free(&c);
    call_shot_limit();
}