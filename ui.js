import {choose,flash,install} from './radio.js';
const $=id=>document.getElementById(id);
const catalog=await fetch('./catalogue.json',{cache:'no-cache'}).then(r=>{if(!r.ok)throw Error('目录加载失败');return r.json();});
const byId=new Map(catalog.apps.map(a=>[a.id,a]));
const selected=new Set(catalog.defaultApps), opts=new Set();
let busy=false, flashedHash=null;
const deps=()=>{
  const ids=new Set(selected);
  for(const id of ids)for(const dep of byId.get(id).deps||[])ids.add(dep);
  return [...ids].sort();
};
const features=()=>{
  const all=new Set(opts);
  if(deps().some(id=>byId.get(id).beam))all.add('beam');
  return [...all].sort();
};
function report(text,value){$('progress').textContent=text;$('work').hidden=value===undefined;if(value!==undefined)$('work').value=value;}
function render(){
  const ids=deps(), flags=features(), variant=catalog.variants[flags.join(',')];
  $('features').replaceChildren(...Object.entries(catalog.features).map(([id,title])=>{
    const el=document.createElement('label');el.className='feature';const box=document.createElement('input');box.type='checkbox';box.checked=flags.includes(id);box.disabled=busy||(id==='beam'&&ids.some(i=>byId.get(i).beam));
    box.onchange=()=>{if(box.checked)opts.add(id);else opts.delete(id);render();};el.append(box,document.createTextNode(title));return el;
  }));
  const query=$('search').value.toLowerCase().trim();
  const available=catalog.apps.filter(a=>(!$('category').value||a.category===$('category').value)&&(!$('source').value||a.origin===$('source').value)&&(a.name+' '+a.id).toLowerCase().includes(query));
  $('choices').replaceChildren(...available.map(a=>{
    const el=document.createElement('label');el.className='choice'+(a.status==='pending'?' pending':'');const box=document.createElement('input');box.type='checkbox';box.checked=ids.includes(a.id);box.disabled=busy||a.status==='pending'||(box.checked&&!selected.has(a.id));
    box.onchange=()=>{if(box.checked)selected.add(a.id);else selected.delete(a.id);render();};
    const s=document.createElement('span'),note=document.createElement('small');
    note.textContent=(a.version?a.version+' · ':'')+(a.origin==='community'?'社区':'F4 / 通透')+' · '+(a.status==='pending'?a.detail:a.status==='device'?'已有实机记录':'已编译，待上机')+(a.beam?' · Beam':'');
    s.append(document.createTextNode(a.name),note);el.append(box,s);
    const link=document.createElement('a');link.href=a.source;link.target='_blank';link.rel='noopener';link.textContent='↗';link.ariaLabel=a.name+' 源码或上游记录';el.append(link);return el;
  }));
  $('count').textContent=available.length+' 项 · '+available.filter(a=>a.status!=='pending').length+' 项可选择';
  $('slots').textContent=ids.length;$('space').value=ids.length;
  const error=ids.length>45?'所选应用超过 45 个通用槽。':!variant?'扫描进度条与 Beam 组合超过主固件容量，请取消其中一项。':'';
  $('size').textContent=variant?'主固件 '+variant.bytes.toLocaleString()+' B / 120 KiB':'主固件超出容量';
  $('alert').textContent=error;
  for(const k of ['download','flash','install'])$(k).disabled=busy||!!error;
  $('reset').disabled=busy;
  const url=new URL('https://github.com/iittu/TonTo/issues/new');
  url.searchParams.set('title','[TonTo build] UV-K10 Pro');
  url.searchParams.set('body',JSON.stringify({schema:1,commit:catalog.commit,features:flags,apps:ids},null,2));
  $('fresh').href=url.href;$('fresh').hidden=!!error;
}
async function file(item){
  const res=await fetch(item.url);if(!res.ok)throw Error('下载失败 '+item.url);
  const data=new Uint8Array(await res.arrayBuffer());
  if(data.length!==item.bytes||await hash(data)!==item.sha256)throw Error('SHA-256 不匹配 '+item.url);
  return data;
}
async function hash(data){return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),x=>x.toString(16).padStart(2,'0')).join('');}
function selection(){return {schema:1,commit:catalog.commit,features:features(),apps:deps()};}
async function appFiles(){
  const list=[{...catalog.font,file:'K10Font.app',font:true},...deps().map(id=>byId.get(id))];
  return Promise.all(list.map(async x=>({...x,data:await file(x)})));
}
async function task(fn){if(busy)return;busy=true;render();try{await fn();}catch(e){report(e.name==='NotFoundError'?'已取消选择端口':String(e.message||e));}finally{busy=false;render();}}
$('download').onclick=()=>task(async()=>{
  report('校验主固件、字库与所选 App…',0);
  const archive={},e=new TextEncoder(),selectionInfo=selection(),main=catalog.variants[features().join(',')];
  archive['f4hwn.k10.bin']=await file(main);
  for(const item of await appFiles())archive[(item.font?'':'apps/')+item.file]=item.data;
  for(const [name,item] of Object.entries(catalog.licenses))archive['licenses/'+name]=await file(item);
  archive['selection.json']=e.encode(JSON.stringify(selectionInfo,null,2)+'\n');
  const sums=[];for(const [name,data] of Object.entries(archive))sums.push(await hash(data)+'  '+name);
  archive['SHA256SUMS.txt']=e.encode(sums.join('\n')+'\n');
  const zip=fflate.zipSync(archive,{level:6,mtime:new Date(2000,0,1)}),url=URL.createObjectURL(new Blob([zip],{type:'application/zip'}));
  const a=document.createElement('a');a.href=url;a.download='TonTo-K10-Pro-'+(await hash(zip)).slice(0,12)+'.zip';a.click();setTimeout(()=>URL.revokeObjectURL(url),30000);
  report('ZIP 已生成 · SHA-256 '+await hash(zip),1);
});
$('flash').onclick=()=>$('confirm').showModal();
$('confirm').addEventListener('close',()=>{if($('confirm').returnValue==='flash')task(async()=>{
  const port=await choose(1);report('验证所选固件…',0);
  const image=catalog.variants[features().join(',')];
  await appFiles();
  await flash(port,await file(image),report);
  flashedHash=image.sha256;
  report('主固件各页已确认。正常开机后，点击安装所选 App 和字库。',1);
});});
$('install').onclick=()=>task(async()=>{
  if(deps().some(i=>byId.get(i).beam)&&flashedHash!==catalog.variants[features().join(',')].sha256)throw Error('本组合依赖 Beam 接口，请先从本页写入所选主固件，再连接同一台 K10。');
  const port=await choose(65535);report('验证字库及应用…',0);await install(port,await appFiles(),report);
});
$('reset').onclick=()=>{selected.clear();catalog.defaultApps.forEach(id=>selected.add(id));opts.clear();render();};
for(const k of ['search','category','source'])$(k).oninput=render;
render();

$('result').onclick=async()=>{
  const n=$('issue').value,box=$('resultBox');
  if(!/^[1-9][0-9]{0,8}$/.test(n)){box.textContent='请输入有效的 Issue 编号';return;}
  try{
    const r=await fetch('./jobs/'+n+'.json',{cache:'no-cache'});
    if(r.status===404){box.textContent='尚无结果。请确认请求已提交，稍后重试。';return;}
    if(!r.ok)throw Error('无法读取编译结果');
    const info=await r.json();
    const link=document.createElement('a');link.href='./jobs/'+n+'.zip';link.download='TonTo-build-'+n+'.zip';
    link.textContent='下载第 '+n+' 号编译包';
    box.replaceChildren(link,document.createElement('br'),document.createTextNode('SHA-256 '+info.sha256));
  }catch(e){box.textContent=e.message;}
};
