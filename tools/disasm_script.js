/* Read-only UE3 (ArVer 869) UnrealScript bytecode disassembler for single functions.
   node tools/disasm_script.js package.upk 'Class.Function' [...more] */
const {load}=require('./inspect_package.js');
const NATIVE={129:'!',130:'&&',131:'^^',132:'||',133:'*=b',134:'/=b',135:'+=b',136:'-=b',137:'++pre',138:'--pre',
 139:'++post',140:'--post',141:'~',143:'-pre',144:'*i',145:'/i',146:'+i',147:'-i',148:'<<',149:'>>',150:'<i',151:'>i',
 152:'<=i',153:'>=i',154:'==i',155:'!=i',156:'&',157:'^',158:'|',159:'*=i',160:'/=i',161:'+=i',162:'-=i',163:'++i',
 164:'--i',165:'++pi',166:'--pi',167:'Rand',168:'@',169:'-f(pre)',170:'**',171:'*f',172:'/f',173:'%f',174:'+f',175:'-f',
 176:'<f',177:'>f',178:'<=f',179:'>=f',180:'==f',181:'!=f',182:'*=f',183:'/=f',184:'+=f',185:'-=f',186:'Abs',187:'Sin',
 188:'Cos',189:'Tan',190:'Atan',191:'Exp',192:'Loge',193:'Sqrt',194:'Square',195:'FRand',196:'>>>',
 242:'==b',243:'!=b',244:'FMin',245:'FMax',246:'FClamp',247:'Lerp',249:'Min',250:'Max',251:'Clamp',
 210:'~=f',215:'VSize',216:'Normal',203:'!=v',217:'==v',212:'*v f',213:'*f v',214:'/v f',215:'+v',216:'-v',
 219:'dot',220:'cross',221:'*=vf',222:'/=vf',223:'+=v',224:'-=v',225:'VSize',226:'Normal',
 112:'$',113:'GotoState',114:'==o',119:'!=o',117:'Log',118:'Assert?',122:'==n',123:'!=n',124:'Vect?',
 258:'ClassIsChildOf',259:'PlayAnim',256:'Sleep',261:'FinishAnim',262:'SetCollision',266:'Move',267:'SetLocation',
 280:'SetTimer',281:'IsInState',283:'SetCollisionSize',284:'GetStateName',298:'SetBase',299:'SetRotation',
 300:'MirrorVectorByNormal',303:'IsA',304:'AllActors',305:'ChildActors',306:'BasedActors',307:'TouchingActors',
 309:'TraceActors',310:'RadiusActors',311:'VisibleActors',312:'VisibleCollidingActors',313:'DynamicActors',
 320:'RotRand',321:'CollidingActors',};
function disasm(p, idx){
  const e=p.exports[idx-1],b=p.b;let o=e.off+4;
  const name=v=>{const i=Number(v&0xffffffffn);return p.names?p.names[i]:i;};
  // properties: expect None
  const rq=()=>{const v=b.readBigUInt64LE(o);o+=8;return v;};
  const ri=()=>{const v=b.readInt32LE(o);o+=4;return v;};
  const fname=v=>{try{return p.fname(v);}catch{return '?name';}};
  const none=fname(rq()); if(none!=='None') throw Error('props not None: '+none);
  const next=ri(),sup=ri(),stext=ri(),children=ri(),cpp=ri(),line=ri(),tpos=ri(),memsize=ri(),size=ri();
  const start=o,end=o+size;
  const obj=v=>v?p.full(v).split('.').slice(-1)[0]:'None';
  const out=[];
  function expr(){
    const at=o-start,t=b[o++];
    const u16=()=>{const v=b.readUInt16LE(o);o+=2;return v;};
    const i32=()=>ri(),f32=()=>{const v=b.readFloatLE(o);o+=4;return v;};
    const nm=()=>fname(rq());
    const args=()=>{const a=[];while(b[o]!==0x16){a.push(expr());}o++;return a;};
    switch(t){
      case 0x00:case 0x01:case 0x02:case 0x03:case 0x48:return obj(i32());
      case 0x04:return 'return '+expr();
      case 0x05:{o+=5;return `switch (${expr()})`;}
      case 0x0A:{const n=u16();return n===0xffff?'default:':`case ${expr()}: (next ${n})`;}
      case 0x06:return 'goto '+u16();
      case 0x07:{const j=u16();return `if !(${expr()}) goto ${j}`;}
      case 0x08:return 'stop';
      case 0x0B:return 'nothing';
      case 0x0C:{const l=[];for(;;){const n=nm(),at=ri();if(n==='None')break;l.push(`${n}@${at}`);}return 'labels '+l.join(' ');}
      case 0x0D:return 'GotoLabel '+expr();
      case 0x0E:{i32();return expr();}
      case 0x0F:{const l=expr();return `${l} = ${expr()}`;}
      case 0x10:{const i=expr();return `${expr()}[${i}]`;}
      case 0x11:{const fields=Array.from({length:5},()=>expr());return `new(${fields.join(', ')})`;}
      case 0x12:case 0x19:{const c=expr();u16();i32();o++;return `${c}.${expr()}`;}
      case 0x14:{const l=expr();return `${l} = ${expr()}`;}
      case 0x16:return ')';
      case 0x17:return 'self';
      case 0x18:{u16();return expr();}
      case 0x1A:{const i=expr();return `${expr()}[${i}]`;}
      case 0x1B:{const n=nm();return `${n}(${args().join(', ')})`;}
      case 0x1C:{const f=i32();return `${obj(f)}(${args().join(', ')})`;}
      case 0x1D:return String(i32());
      case 0x1E:return String(+f32().toFixed(6));
      case 0x1F:{let s='';while(b[o])s+=String.fromCharCode(b[o++]);o++;return JSON.stringify(s);}
      case 0x20:return 'obj:'+obj(i32());
      case 0x21:return `'${nm()}'`;
      case 0x22:return `rot(${i32()},${i32()},${i32()})`;
      case 0x23:{const v=[f32(),f32(),f32()];return `vect(${v})`;}
      case 0x24:case 0x2C:return String(b[o++]);
      case 0x25:return '0';case 0x26:return '1';case 0x27:return 'true';case 0x28:return 'false';
      case 0x2A:return 'None';
      case 0x2D:return expr();
      case 0x2E:{const c=i32();return `cast<${obj(c)}>(${expr()})`;}
      case 0x2F:{const iterator=expr();return `foreach ${iterator} (end ${u16()})`;}
      case 0x30:return 'iterator end';
      case 0x31:return 'iterator next';
      case 0x35:{const f=i32();i32();o+=2;return `${expr()}.${obj(f)}`;}
      case 0x36:return `${expr()}.Length`;
      case 0x38:{o++;return expr();}
      case 0x3A:{i32();return 'return';}
      case 0x40:{const array=expr();const at=expr(),n=expr();o++;return `${array}.Remove(${at}, ${n})`;}
      case 0x41:o+=13;return null;
      case 0x45:{const c=expr();u16();const a=expr();u16();return `(${c} ? ${a} : ${expr()})`;}
      case 0x49:{u16();const v=expr();o++;return 'default='+v;}
      case 0x4A:return '<empty>';
      case 0x53:return 'EOS';
      case 0x55:{const array=expr();u16();const value=expr();o++;return `${array}.AddItem(${value})`;}
      case 0x37:{const n=nm();return `global.${n}(${args().join(', ')})`;}
      case 0x13:{const c=i32();return `metacast<${obj(c)}>(${expr()})`;}
      case 0x3B:case 0x3C:case 0x3D:case 0x3E:return `${t&1?'==':'!='}delegate(${args().join(', ')})`;
      case 0x3F:return 'EmptyDelegate';
      case 0x42:{o++;i32();const n=nm();return `delegate ${n}(${args().join(', ')})`;}
      case 0x43:{const n=nm();i32();return `@${n}`;}
      case 0x44:{const l=expr();return `${l} = ${expr()}`;}
      case 0x58:{const a=expr(),it=expr();const hi=b[o++];const ix=expr();return `foreach ${a}(${it}${hi?', '+ix:''}) (end ${u16()})`;}
      default:
        if(t>=0x60){const n=t<0x70?((t-0x60)<<8)|b[o++]:t;return `${NATIVE[n]||'native'+n}(${args().join(', ')})`;}
        throw Error(`token 0x${t.toString(16)} at ${at}`);
    }
  }
  while(o<end){const at=o-start;let s;try{s=expr();}catch(err){out.push(`${at}: <${err.message}>`);break;}if(s!==null)out.push(`${String(at).padStart(4)}: ${s}`);}
  return out.join('\n');
}
module.exports={disasm};
if(require.main===module){
  const p=load(process.argv[2],'/tmp/mn9-lzo-block');
  for(const want of process.argv.slice(3)) p.exports.forEach((e,k)=>{
    if(p.full(k+1)===want&&(p.classOf(e)==='Function'||p.classOf(e)==='State')){console.log('== '+want);console.log(disasm(p,k+1));}});
}
