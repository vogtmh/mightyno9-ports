#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "weapon_texture.h"
int main(int argc,char **argv) {
    assert(argc==3);
    Character c;char error[256];
    assert(character_load(&c,argv[1],error,sizeof(error))==0);
    WeaponTextures w;
    assert(weapon_textures_load(&w,&c,"/not-present/shot-pattern.rgba")<0);
    assert(weapon_texture_index(&w,0,0,1,0)==-1);
    assert(weapon_textures_load(&w,&c,argv[2])==0);
    unsigned affected=0;
    for(unsigned s=0;s<c.section_count;s++) {
        const int index=weapon_texture_index(&w,s,0,1,0);
        if(!(c.sections[s].flags&CHAR_ARM_BUSTER)){assert(index==-1);continue;}
        affected++;assert(index>=0);
        const LevelTexture *base=&c.textures[c.sections[s].diffuse],*first=&w.textures[index];
        assert(weapon_texture_index(&w,s,1,1,0)==-1);
        assert(weapon_texture_index(&w,s,0,0,0)==-1);
        assert(weapon_texture_index(&w,s,0,1,0.36f)==-1);
        assert(weapon_texture_index(&w,s,0,1,0.125f)==index+2);
        for(int f=0;f<WEAPON_TEXTURE_FRAMES;f++) {
            const LevelTexture *t=&w.textures[index+f];
            for(size_t k=3;k<t->size;k+=4)assert(t->data[k]==base->data[k]);
        }
        assert(memcmp(first->data,w.textures[index+2].data,first->size)!=0);
    }
    assert(affected==2);
    Character stripped;
    WeaponTextures stripped_weapon;
    assert(character_load(&stripped,argv[1],error,sizeof(error))==0);
    assert(weapon_textures_load(&stripped_weapon,&stripped,argv[2])==0);
    assert(character_release_textures(&stripped)==0);
    assert(stripped.blob_size<c.blob_size);
    for(unsigned t=0;t<c.texture_count;t++) {
        assert(c.textures[t].data);
        assert(!stripped.textures[t].data);
    }
    assert(stripped_weapon.count==w.count);
    assert(!memcmp(stripped_weapon.section,w.section,sizeof(w.section)));
    for(unsigned t=0;t<w.count;t++) {
        assert(stripped_weapon.textures[t].size==w.textures[t].size);
        assert(!memcmp(stripped_weapon.textures[t].data,w.textures[t].data,w.textures[t].size));
    }
    printf("%u cannon sections, %u texture frames: alpha and state isolation passed\n",affected,w.count);
    weapon_textures_free(&stripped_weapon);character_free(&stripped);
    weapon_textures_free(&w);character_free(&c);
    return 0;
}