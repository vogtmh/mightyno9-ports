/* Read-only UE3 tagged-property inspector. Native LZO helper avoids Python dependencies.
   node tools/inspect_package.js package.upk 'object-path|class-regex' [lzo-helper]
   Based on this project's ue3pkg.py layout, not a general UE3 parser. */
const fs = require('fs');
const {execFileSync} = require('child_process');
class Reader {
    constructor(b, p=0) { this.b=b; this.p=p; }
    i() { const v=this.b.readInt32LE(this.p); this.p+=4; return v; }
    q() { const v=this.b.readBigUInt64LE(this.p); this.p+=8; return v; }
    str() { const n=this.i(), size=Math.abs(n)*(n<0?2:1); const s=this.b.toString(n<0?'utf16le':'latin1',this.p,this.p+size); this.p+=size; return s.replace(/\0+$/,''); }
}
function load(path, helper) {
    const raw=fs.readFileSync(path); let r=new Reader(raw,12);
    r.str(); r.i();
    const nc=r.i(), no=r.i(), ec=r.i(), eo=r.i(), ic=r.i(), io=r.i();
    r.p+=4+12+4+16; const ng=r.i(); r.p+=ng*12+8;
    const compression=r.i(), count=r.i(), chunks=[];
    for(let k=0;k<count;k++) chunks.push([r.i(),r.i(),r.i(),r.i()]);
    let b=raw;
    if(count) {
        b=Buffer.alloc(Math.max(...chunks.map(c=>c[0]+c[1]))); raw.copy(b,0,0,chunks[0][0]);
        if(compression!==2) throw Error('Only LZO supported');
        for(const [off,size,coff] of chunks) {
            r=new Reader(raw,coff+16); let rem=size; const blocks=[];
            while(rem>0) {const cs=r.i(),us=r.i(); blocks.push([cs,us]); rem-=us;}
            let dst=off;
            for(const [cs,us] of blocks) {
                const dec=execFileSync(helper,[String(cs),String(us)],{input:raw.subarray(r.p,r.p+cs),maxBuffer:us+1024});
                if(dec.length!==us) throw Error('Block size mismatch');
                dec.copy(b,dst); dst+=us; r.p+=cs;
            }
        }
    }
    r=new Reader(b,no); const names=[];
    for(let k=0;k<nc;k++){names.push(r.str());r.p+=8;}
    const fname=v=>{const idx=Number(v&0xffffffffn),n=Number(v>>32n);if(idx>=names.length)throw Error('Bad name');return names[idx]+(n?'_'+(n-1):'');};
    const imports=[],exports=[];
    r=new Reader(b,io);
    for(let k=0;k<ic;k++){r.q();const cls=fname(r.q()),outer=r.i(),name=fname(r.q());imports.push({cls,outer,name});}
    r=new Reader(b,eo);
    for(let k=0;k<ec;k++) {
        const cls=r.i(),sup=r.i(),outer=r.i(),name=fname(r.q()),arch=r.i(),flags=r.q(),size=r.i(),off=r.i();
        r.i();const nets=r.i();r.p+=nets*4+20;exports.push({cls,sup,outer,name,arch,flags,size,off});
    }
    const entry=i=>i>0?exports[i-1]:imports[-i-1];
    const full=i=>{let a=[];for(let n=0;i&&n<64;n++){const e=entry(i);if(!e)return '?';a.unshift(e.name);i=e.outer;}return a.join('.');};
    function props(r,end) {
        const out={};
        while(r.p+8<=end) {
            const name=fname(r.q());if(name==='None')return out;
            const type=fname(r.q()); let size=r.i();const index=r.i();
            if(!type.endsWith('Property')||size<0||r.p+size>end)throw Error('Bad property');
            let val,struct;
            if(type==='StructProperty')struct=fname(r.q());
            if(type==='BoolProperty'){val=!!b[r.p++];size=0;}
            else if(type==='ByteProperty'){const en=fname(r.q());val=size===8&&en!=='None'?fname(b.readBigUInt64LE(r.p)):b[r.p];}
            else if(['ObjectProperty','ComponentProperty','ClassProperty'].includes(type)){val={ref:b.readInt32LE(r.p),path:full(b.readInt32LE(r.p))};}
            else if(type==='IntProperty')val=b.readInt32LE(r.p);
            else if(type==='FloatProperty')val=b.readFloatLE(r.p);
            else if(type==='NameProperty')val=fname(b.readBigUInt64LE(r.p));
            else if(type==='StrProperty')val=new Reader(b,r.p).str();
            else if(struct&&['Vector','Vector2D','LinearColor','Rotator'].includes(struct))val=Array.from({length:size/4},(_,k)=>struct==='Rotator'?b.readInt32LE(r.p+k*4):b.readFloatLE(r.p+k*4));
            else if(type==='ArrayProperty'&&size>=4){
                const n=b.readInt32LE(r.p);val={count:n,offset:r.p,size};
                if(n>0&&n<2000){try {const rr=new Reader(b,r.p+4);val.items=Array.from({length:n},()=>props(rr,r.p+size));}catch{}}
            } else if(struct){try{val=props(new Reader(b,r.p),r.p+size);}catch{val={struct,offset:r.p,size};}}
            else val={offset:r.p,size};
            out[name+(index?'['+index+']':'')]=val;r.p+=size;
        }
        throw Error('Unterminated properties');
    }
    function object(i) {
        const e=exports[i-1];let start=e.off;
        if(e.flags&0x0200000000000000n){const rr=new Reader(b,start),node=rr.i();rr.p+=10;const n=rr.i();rr.p+=n*12+(node?4:0);start=rr.p;}
        for(const skip of [4,8,16])try{const rr=new Reader(b,start+skip);return {props:props(rr,e.off+e.size),tail:rr.p};}catch{}
        return {error:'Cannot parse properties'};
    }
    return {b,exports,full,object,fname,classOf:e=>e.cls?entry(e.cls).name:'Class'};
}
module.exports={load};
if(require.main===module){
    const pkg=load(process.argv[2],process.argv[4]||'/tmp/mn9-lzo-block');const re=new RegExp(process.argv[3]||'.','i');
    pkg.exports.forEach((e,k)=>{const path=pkg.full(k+1),cls=pkg.classOf(e);if(re.test(path)||re.test(cls))console.log(JSON.stringify({index:k+1,path,cls,...pkg.object(k+1)},null,2));});
}