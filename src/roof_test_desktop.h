#ifndef MN9_ROOF_TEST_DESKTOP_H
#define MN9_ROOF_TEST_DESKTOP_H

typedef struct {
    GLuint program, *textures, frames;
    unsigned texture_count;
    uint32_t *offsets, *pairs, *shadows;
    float (*params)[13]; /* lightmap scales[6], shadow UV transform[4], shadow bias/scale/exponent[3] */
    int mode, sun;
    int no_shadows;  /* Graphics menu: sample `white` instead of the shadow map */
    GLuint white;
    unsigned draws;
} RoofTest;

static void roof_test_title(const RoofTest *r,SDL_Window *window) {
    if(!r->program)return;
    const char *names[]={"CURRENT","source flat","normal lighting","reflection texture","coverage","reflected lighting","direct specular test","normal texture diagnostic","paint mask diagnostic"};
    char title[240];
    snprintf(title,sizeof(title),"Roof A/B: %s | sun %s",names[r->mode],r->sun?"ON":"OFF");
    SDL_SetWindowTitle(window,title);
}

/* Source textures must decode sRGB before interpolation. Do not use pow on
   an already-filtered color, or decode the explicitly linear normal map. */
static GLuint roof_texture(const LevelTexture *t,uint32_t sampler) {
    GLuint id=upload_texture(t,0);
    const GLint address[]={GL_REPEAT,GL_CLAMP_TO_EDGE,GL_MIRRORED_REPEAT};
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,address[(sampler>>8)&3]);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,address[(sampler>>16)&3]);
    if(sampler&1) {
        const uint8_t *p=t->data;
        for(int m=0;m<t->mips;m++) {
            const unsigned w=t->width>>m?t->width>>m:1,h=t->height>>m?t->height>>m:1;
            const GLsizei size=(GLsizei)level_mip_size(t->format,w,h);
            const GLenum fmt=t->format==TEX_DXT1?GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT:GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT;
            glCompressedTexImage2D(GL_TEXTURE_2D,m,fmt,w,h,0,size,p);p+=size;
        }
    }
    return id;
}

static void roof_test_free(RoofTest *r) {
    if(r->program)glDeleteProgram(r->program);
    if(r->textures)glDeleteTextures((GLsizei)r->texture_count,r->textures);
    if(r->frames)glDeleteBuffers(1,&r->frames);
    free(r->textures);free(r->offsets);free(r->pairs);free(r->shadows);free(r->params);
    memset(r,0,sizeof(*r));
}

static int roof_test_load(RoofTest *r,const char *path,const Level *level) {
    if(!path)return 0;
    RoofMaterial m;
    if(roof_material_load(&m,path,level))return -1;
    int result=-1;
    const uint32_t h6=m.record_count;
    r->texture_count=m.texture_count;
    r->textures=calloc(m.texture_count,sizeof(GLuint));
    if(!r->textures)goto done;
    for(unsigned i=0;i<m.texture_count;i++)r->textures[i]=roof_texture(&m.textures[i],m.samplers[i]);
    /* The RoofTest takes over the per-batch tables. */
    r->offsets=m.offsets;r->pairs=m.pairs;r->shadows=m.shadows;r->params=m.params;
    m.offsets=m.pairs=m.shadows=NULL;m.params=NULL;
    glGenBuffers(1,&r->frames);glBindBuffer(GL_ARRAY_BUFFER,r->frames);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)m.frames_size,m.frames,GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    const char *vs=
        "#version 120\n"
        "attribute vec3 tangent,bitangent,normal;varying vec3 T,B,N,eye;varying vec2 uv,lm;uniform vec3 camera;"
        "void main(){T=tangent;B=bitangent;N=normal;vec3 view=camera-gl_Vertex.xyz;"
        "eye=vec3(dot(view,T),dot(view,B),dot(view,N));uv=gl_MultiTexCoord0.xy;"
        "lm=gl_MultiTexCoord1.xy;gl_Position=gl_ProjectionMatrix*gl_Vertex;}";
    const char *ps=
        "#version 120\n"
        "varying vec3 T,B,N,eye;varying vec2 uv,lm;"
        "uniform sampler2D baseMap,paintMap,normalMap,reflectionMap,reflectMask,averageMap,directionMap,shadowMap;"
        "uniform int mode,sunOn;uniform vec3 averageScale,directionalScale,shadowDecode;uniform vec4 shadowXform;"
        "vec3 weights(vec3 v){vec3 w=clamp(vec3(dot(v,vec3(0.,.816497,.577350)),"
        "dot(v,vec3(-.707107,-.408248,.577350)),dot(v,vec3(.707107,-.408248,.577350))),0.,1.);return w*w;}"
        "void main(){vec3 n=normalize(N),t=normalize(T-n*dot(T,n));"
        "vec3 b=normalize(cross(n,t))*(dot(cross(n,t),B)<0.?-1.:1.);"
        "vec3 v=mode>=2?normalize(texture2D(normalMap,uv).rgb*2.-1.):vec3(0.,0.,1.);"
        "vec3 average=texture2D(averageMap,lm).rgb*averageScale,directional=texture2D(directionMap,lm).rgb*directionalScale;"
        "vec3 light=average*dot(directional,weights(v));"
        "vec3 world=normalize(t*v.x+b*v.y+n*v.z);"
        /* Engine SDF decode of the sun's linear PF_G8 shadow map, as in its TLightPixelShader. */
        "float shadow=pow(clamp((texture2D(shadowMap,lm*shadowXform.xy+shadowXform.zw).r+shadowDecode.x)*shadowDecode.y,0.,1.),shadowDecode.z);"
        "if(sunOn!=0)light+=vec3(1.25,1.1140776,.7244333)*shadow*max(dot(world,normalize(vec3(-.82091216,.25677663,.51006763))),0.);"
        "vec3 base=mix(texture2D(baseMap,uv).rgb,vec3(.2,.04,0.),texture2D(paintMap,uv).rgb);"
        "vec3 e=normalize(eye),reflected=2.*dot(v,e)*v-e;"
        "if(mode>=3)base=mix(base,texture2D(reflectionMap,reflected.xy).rgb,texture2D(reflectMask,uv).rgb*.25);"
        "vec3 result=base*light;"
        /* FSceneView defaults diffuse/specular overrides to (0,0,0,1).
           The source material's specular constant is .1, not reflection-mask weighted. */
          "if(mode>=5)result+=.1*average*dot(directional,weights(reflected));"
          /* Recovered direct-light variant: .1*saturate(dot(reflect(-eye,N),L)),
              with no gloss exponent. Light binding/shadowing remain approximate. */
          "if(mode>=6 && sunOn!=0){vec3 direction=normalize(vec3(-.82091216,.25677663,.51006763));"
          "vec3 tangentLight=normalize(vec3(dot(direction,T),dot(direction,B),dot(direction,N)));"
          "result+=vec3(1.25,1.1140776,.7244333)*.1*shadow*clamp(dot(reflected,tangentLight),0.,1.);}"
        "gl_FragColor=vec4(pow(max(result,0.),vec3(1./2.2)),1.);"
          "if(mode==4)gl_FragColor=vec4(1.,0.,1.,1.);"
          "if(mode==7)gl_FragColor=vec4(v*.5+.5,1.);"
          "if(mode==8)gl_FragColor=vec4(texture2D(paintMap,uv).rgb,1.);}";
    GLuint v=material_shader(GL_VERTEX_SHADER,vs),p=material_shader(GL_FRAGMENT_SHADER,ps);
    if(!v||!p){if(v)glDeleteShader(v);if(p)glDeleteShader(p);goto done;}
    r->program=glCreateProgram();glAttachShader(r->program,v);glAttachShader(r->program,p);
    glBindAttribLocation(r->program,6,"tangent");glBindAttribLocation(r->program,7,"bitangent");glBindAttribLocation(r->program,10,"normal");
    glLinkProgram(r->program);glDeleteShader(v);glDeleteShader(p);
    GLint ok;glGetProgramiv(r->program,GL_LINK_STATUS,&ok);
    if(!ok){char log[4096];glGetProgramInfoLog(r->program,sizeof(log),NULL,log);fprintf(stderr,"Roof shader: %s\n",log);goto done;}
    glUseProgram(r->program);
    const char *names[]={"baseMap","paintMap","normalMap","reflectionMap","reflectMask","averageMap","directionMap","shadowMap"};
    for(int i=0;i<8;i++)glUniform1i(glGetUniformLocation(r->program,names[i]),i);
    glUseProgram(0);
    r->mode=5;r->sun=1;
    if(glGetError()!=GL_NO_ERROR)goto done;
    printf("Roof material: %u verified batches\n",h6);
    result=0;
done:
    roof_material_free(&m);
    if(result)roof_test_free(r);
    return result;
}

static int roof_test_begin(RoofTest *r,uint32_t batch,const Camera *cam,int lit) {
    if(!r->program||!r->mode||!lit||r->offsets[batch]==UINT32_MAX)return 0;
    for(int i=0;i<7;i++){glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,r->textures[i<5?i:5+2*r->pairs[batch]+(i-5)]);}
    glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,r->no_shadows&&r->white?r->white:r->textures[r->shadows[batch]]);
    glActiveTexture(GL_TEXTURE0);glBindBuffer(GL_ARRAY_BUFFER,r->frames);
    const GLuint attrs[]={6,7,10};
    for(int i=0;i<3;i++) {
        glEnableVertexAttribArray(attrs[i]);
        glVertexAttribPointer(attrs[i],3,GL_FLOAT,GL_FALSE,36,(const void *)(size_t)(r->offsets[batch]+i*12));
    }
    glUseProgram(r->program);
    glUniform3fv(glGetUniformLocation(r->program,"camera"),1,cam->pos);
    glUniform1i(glGetUniformLocation(r->program,"mode"),r->mode);
    glUniform1i(glGetUniformLocation(r->program,"sunOn"),r->sun);
    glUniform3fv(glGetUniformLocation(r->program,"averageScale"),1,r->params[batch]);
    glUniform3fv(glGetUniformLocation(r->program,"directionalScale"),1,r->params[batch]+3);
    glUniform4fv(glGetUniformLocation(r->program,"shadowXform"),1,r->params[batch]+6);
    glUniform3fv(glGetUniformLocation(r->program,"shadowDecode"),1,r->params[batch]+10);
    r->draws++;return 1;
}

static void roof_test_end(GLuint level_buffer) {
    glUseProgram(0);glDisableVertexAttribArray(6);glDisableVertexAttribArray(7);glDisableVertexAttribArray(10);
    glBindBuffer(GL_ARRAY_BUFFER,level_buffer);glActiveTexture(GL_TEXTURE0);
}
#endif