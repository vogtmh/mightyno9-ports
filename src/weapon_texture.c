#include "weapon_texture.h"
#include "file_io.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void weapon_textures_free(WeaponTextures *w) {
    for(unsigned i=0;i<w->count;i++)free((void *)w->textures[i].data);
    free(w->textures);
    memset(w,0,sizeof(*w));
    for(int i=0;i<WEAPON_TEXTURE_SECTIONS;i++)w->section[i]=-1;
}

int weapon_textures_load(WeaponTextures *w,const Character *c,const char *path) {
    memset(w,0,sizeof(*w));
    for(int i=0;i<WEAPON_TEXTURE_SECTIONS;i++)w->section[i]=-1;
    unsigned char pattern[128*8*4];
    size_t n;
    unsigned char *file=file_read_all(path,&n);
    if(!file)return -1;
    if(n==sizeof(pattern))memcpy(pattern,file,n);
    free(file);
    if(n!=sizeof(pattern)||c->section_count>WEAPON_TEXTURE_SECTIONS)return -1;
    unsigned eligible=0;
    for(unsigned i=0;i<c->section_count;i++)if(c->sections[i].flags&CHAR_ARM_BUSTER)eligible++;
    if(!eligible)return -1;
    w->textures=calloc(eligible*WEAPON_TEXTURE_FRAMES,sizeof(LevelTexture));
    if(!w->textures)return -1;
    for(unsigned s=0;s<c->section_count;s++) {
        const CharSection *cs=&c->sections[s];
        if(!(cs->flags&CHAR_ARM_BUSTER))continue;
        if(cs->diffuse<0||(unsigned)cs->diffuse>=c->texture_count)continue;
        const LevelTexture *base=&c->textures[cs->diffuse];
        if(base->format!=TEX_RGBA8||!base->width||!base->height||base->width>1024||base->height>1024)continue;
        const size_t bytes=(size_t)base->width*base->height*4;
        if(base->size<bytes)continue;
        w->section[s]=(int)w->count;
        for(int frame=0;frame<WEAPON_TEXTURE_FRAMES;frame++) {
            unsigned char *pixels=malloc(bytes);
            if(!pixels){weapon_textures_free(w);return -1;}
            for(unsigned y=0;y<base->height;y++)for(unsigned x=0;x<base->width;x++) {
                const size_t off=((size_t)y*base->width+x)*4;
                /* Original input texture and instance speed are known; the stripped
                   shader's UV mapping/blend is approximated. Keep block edges sharp. */
                const unsigned px=(x*128/base->width+frame*128/WEAPON_TEXTURE_FRAMES)%128;
                const unsigned py=y*8/base->height;
                const float mask=pattern[(py*128+px)*4]/255.0f;
                const float amount=0.18f+0.82f*mask;
                const float yellow[3]={255,225,12};
                for(int k=0;k<3;k++)pixels[off+k]=(unsigned char)(base->data[off+k]*(1-amount)+yellow[k]*amount+0.5f);
                pixels[off+3]=base->data[off+3]; /* preserve original cutouts exactly */
            }
            w->textures[w->count++]=(LevelTexture){TEX_RGBA8,base->width,base->height,1,(uint32_t)bytes,pixels,base->flags};
        }
    }
    if(!w->count){weapon_textures_free(w);return -1;}
    return 0;
}

int weapon_texture_index(const WeaponTextures *w,unsigned section,int photon,int buster,float time) {
    if(!w||!w->textures||section>=WEAPON_TEXTURE_SECTIONS||photon||!buster||!(time>=0&&time<0.35f))return -1;
    const int first=w->section[section];
    if(first<0)return -1;
    /* Spw09_Body1 Ph_Speed=2 cycles/s. No automatic firing or pose changes. */
    const int frame=(int)(time*2*WEAPON_TEXTURE_FRAMES)%WEAPON_TEXTURE_FRAMES;
    return (unsigned)(first+frame)<w->count?first+frame:-1;
}