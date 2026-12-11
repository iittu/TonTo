import {occupied,setActivity} from './activity.js';
import {choose,flash,FontSlotConflictError,install,knownRuntimePorts,waitForRuntime} from './radio.js';
import {encodeBundle,decodeBundle,MAX_BUNDLE} from './bundle.js';
const $=id=>document.getElementById(id);
const svgNamespace='http://www.w3.org/2000/svg';
const iconFile=new URL('./icons.svg',import.meta.url);
const categoryIcons=new Set(['radio','tools','games','demos']);
function icon(name){
  const svg=document.createElementNS(svgNamespace,'svg');
  const use=document.createElementNS(svgNamespace,'use');
  svg.setAttribute('class','icon');
  svg.setAttribute('aria-hidden','true');
  use.setAttribute('href',iconFile.href+'#'+name);
  svg.append(use);
  return svg;
}
async function openCatalogue(){
  $('retryCatalogue').hidden=true;
  $('size').textContent='正在读取固件目录…';
  let catalog;
  try{
    const response=await fetch('./catalogue.json',{cache:'no-cache'});
    if(!response.ok)throw Error();
    catalog=await response.json();
    if(!Array.isArray(catalog.apps)||!Array.isArray(catalog.defaultApps)||!catalog.variants||!catalog.features)throw Error();
  }catch{
    $('size').textContent='固件目录暂时无法加载。';
    $('retryCatalogue').hidden=false;
    return;
  }
  setupCatalogue(catalog);
}
$('retryCatalogue').onclick=openCatalogue;
openCatalogue();

function setupCatalogue(catalog){
  const byId=new Map(catalog.apps.map(a=>[a.id,a]));
  const selected=new Set(catalog.defaultApps), opts=new Set();
  const haveSerial=!!navigator.serial;
  let pending=null, imported=null, writing=false, chosenOnly=false;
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
  function render(resetScroll=false){
    const busy=occupied();
    const ids=deps(), flags=features(), variant=catalog.variants[flags.join(',')];
    const focusedOption=document.activeElement?.dataset.option;
    $('features').replaceChildren(...Object.entries(catalog.features).map(([id,title])=>{
      const el=document.createElement('label');el.className='feature';const box=document.createElement('input');box.type='checkbox';box.checked=flags.includes(id);box.disabled=busy||(id==='beam'&&ids.some(i=>byId.get(i).beam));
      box.dataset.option='feature-'+id;
      box.onchange=()=>{if(box.checked)opts.add(id);else opts.delete(id);render();};el.append(box,document.createTextNode(title));return el;
    }));
    const query=$('search').value.toLowerCase().trim();
    const available=catalog.apps.filter(a=>(!chosenOnly||ids.includes(a.id))&&(!$('category').value||a.category===$('category').value)&&(!$('source').value||a.origin===$('source').value)&&(a.name+' '+a.id).toLowerCase().includes(query));
    const scroll=$('choicesScroll'), scrollTop=resetScroll?0:scroll.scrollTop;
    $('choices').replaceChildren(...available.map(a=>{
      const el=document.createElement('div');el.className='choice'+(a.status==='pending'?' pending':'');
      const label=document.createElement('label'), box=document.createElement('input');
      box.type='checkbox';box.checked=ids.includes(a.id);box.disabled=busy||a.status==='pending'||(box.checked&&!selected.has(a.id));box.dataset.option='app-'+a.id;
      box.onchange=()=>{if(box.checked)selected.add(a.id);else selected.delete(a.id);render();};
      const category=categoryIcons.has(a.category)?a.category:'grid';
      const mark=document.createElement('span'),s=document.createElement('span'),note=document.createElement('small');
      mark.className='app-icon';
      mark.dataset.category=category;
      mark.append(icon(category));
      const required=box.checked&&!selected.has(a.id);
      note.textContent=(a.version?a.version+' · ':'')+(a.origin==='community'?'社区':'F4 / 通透')+' · '+(a.status==='pending'?a.detail:required?'随依赖安装':a.status==='device'?'已有实机记录':'已编译，待上机')+(a.beam?' · Beam':'');
      s.append(document.createTextNode(a.name),note);label.append(box,mark,s);el.append(label);
      const link=document.createElement('a');link.href=a.source;link.target='_blank';link.rel='noopener';link.append(icon('external'));link.ariaLabel=a.name+' 源码或上游记录';el.append(link);return el;
    }));
    scroll.hidden=!available.length;
    scroll.scrollTop=scrollTop;
    if(focusedOption){
      const next=document.querySelector('[data-option="'+CSS.escape(focusedOption)+'"]');
      if(next&&!next.disabled)next.focus({preventScroll:true});
      else if(chosenOnly&&!next)$('chosenApps').focus({preventScroll:true});
    }
    $('count').textContent=available.length?available.length+' 项应用':chosenOnly?'没有符合筛选的已选应用。':'没有匹配的应用。';
    $('allApps').setAttribute('aria-pressed',String(!chosenOnly));
    $('chosenApps').setAttribute('aria-pressed',String(chosenOnly));
    $('chosenCount').textContent=ids.length;
    $('selectedSummary').textContent=ids.length?ids.slice(0,3).map(id=>byId.get(id).name).join('、')+(ids.length>3?' 等 '+ids.length+' 项':''):'当前只安装主固件和中文字库。';
    $('slots').textContent=ids.length;$('space').value=ids.length;
    const error=ids.length>45?'所选应用超过 45 个通用槽。':!variant?'扫描进度条与 Beam 组合超过主固件容量，请取消其中一项。':'';
    $('size').textContent=variant?'主固件 '+variant.bytes.toLocaleString()+' B / 120 KiB':'主固件超出容量';
    $('alert').textContent=error;
    $('alert').hidden=!error;
    for(const k of ['download','downloadBundle'])$(k).disabled=busy||!!error;
    $('flash').disabled=busy||!!error||!haveSerial;
    $('importBundle').disabled=busy;
    $('reset').disabled=busy;
    const url=new URL('https://github.com/iittu/TonTo-uvk10pro/issues/new');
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
  async function prepare(){
    const current=selection();
    if(imported&&JSON.stringify(imported.selection)===JSON.stringify(current))return imported;
    const [main,components]=await Promise.all([file(catalog.variants[current.features.join(',')]),appFiles()]);
    return {selection:current,main,components};
  }
  function saveFile(name,data,type){
    const url=URL.createObjectURL(new Blob([data],{type}));
    const link=document.createElement('a');link.href=url;link.download=name;link.click();
    setTimeout(()=>URL.revokeObjectURL(url),30000);
  }
  document.addEventListener('studio-activity',()=>render());
  async function task(label,fn){if(occupied())return;setActivity(label);try{await fn();}catch(e){report(e.name==='NotFoundError'?'已取消选择端口':String(e.message||e));}finally{setActivity(null);}}
  $('downloadBundle').onclick=()=>task('准备整包 BIN',async()=>{
    report('校验主固件、字库与所选 App…',0);
    const prepared=await prepare();
    const data=encodeBundle(prepared.selection,prepared.main,prepared.components),digest=await hash(data);
    saveFile('TonTo-K10-Pro-'+digest.slice(0,12)+'.tonto.bin',data,'application/octet-stream');
    report('整包 BIN 已生成 · SHA-256 '+digest,1);
  });
  $('importBundle').onchange=()=>task('校验整包 BIN',async()=>{
    const input=$('importBundle'),bundle=input.files[0];input.value='';
    if(!bundle)return;
    if(bundle.size>MAX_BUNDLE)throw Error('整包 BIN 超出 K10 容量。');
    imported=await decodeBundle(await bundle.arrayBuffer(),catalog);
    $('bundleName').textContent=bundle.name;
    selected.clear();imported.selection.apps.forEach(id=>selected.add(id));
    opts.clear();imported.selection.features.forEach(id=>opts.add(id));
    report('已载入并校验整包 · '+selected.size+' 个 App。可以开始刷写。',1);
  });
  $('download').onclick=()=>task('正在打包',async()=>{
    report('校验主固件、字库与所选 App…',0);
    const prepared=await prepare(),archive={}, e=new TextEncoder();
    archive['f4hwn.k10.bin']=prepared.main;
    for(const item of prepared.components)archive[(item.font?'':'apps/')+item.file]=item.data;
    for(const [name,item] of Object.entries(catalog.licenses))archive['licenses/'+name]=await file(item);
    archive['selection.json']=e.encode(JSON.stringify(prepared.selection,null,2)+'\n');
    const sums=[];for(const [name,data] of Object.entries(archive))sums.push(await hash(data)+'  '+name);
    archive['SHA256SUMS.txt']=e.encode(sums.join('\n')+'\n');
    const zip=fflate.zipSync(archive,{level:6,mtime:new Date(2000,0,1)}),digest=await hash(zip);
    saveFile('TonTo-K10-Pro-'+digest.slice(0,12)+'.zip',zip,'application/zip');
    report('ZIP 已生成 · SHA-256 '+digest,1);
  });
  function stage(current){
    for(const [index,step] of [...$('flashSteps').children].entries()){
      step.classList.toggle('finished',index<current);
      if(index===current)step.setAttribute('aria-current','step');
      else step.removeAttribute('aria-current');
    }
  }
  function release(){
    pending=null;writing=false;
    $('reconnect').hidden=true;
    setActivity(null);
  }
  function waitForPermission(message){
    setActivity('等待正常模式 USB');
    report(message,0.58);
    $('reconnect').hidden=false;
    $('authorizeRuntime').focus();
  }
  async function finishInstall(port){
    $('reconnect').hidden=true;
    stage(2);
    setActivity('安装并校验 App');
    report('校验正常模式握手，检查所有目标槽位…',0.58);
    try{
      await install(port,pending,(message,value)=>report(message,0.58+0.42*value));
      stage(3);
      report('刷写完成。主固件页已确认，中文字库及 '+(pending.length-1)+' 个所选 App 读回一致。',1);
      release();
    }catch(e){
      stage(1);
      const detail=e instanceof FontSlotConflictError?e.message:e.message+'。可连接同一台 K10 从 App 阶段继续。';
      waitForPermission('App 安装尚未完成 · '+detail);
    }
  }
  $('authorizeRuntime').onclick=async()=>{
    if(!pending||$('authorizeRuntime').disabled)return;
    $('authorizeRuntime').disabled=$('cancelInstall').disabled=true;
    try{await finishInstall(await choose(65535));}
    catch(e){waitForPermission(e.name==='NotFoundError'?'已取消端口授权。选好的组合还在，可继续连接。':e.message);}
    finally{$('authorizeRuntime').disabled=$('cancelInstall').disabled=false;}
  };
  $('cancelInstall').onclick=()=>{
    if(!pending)return;
    report('已结束本次流程。主固件已写入，字库与所选 App 尚未全部确认。',0.58);
    release();
  };
  addEventListener('beforeunload',event=>{
    if(pending||writing){event.preventDefault();event.returnValue='';}
  });
  $('flash').onclick=()=>{
    $('confirm').returnValue='';
    $('confirm').showModal();
  };
  $('startFlash').onclick=async event=>{
    event.preventDefault();
    if(occupied())return;
    $('confirm').close();
    setActivity('准备整包刷写');
    stage(0);
    try{
      const port=await choose(1);
      report('正在核验主固件、字库和全部所选 App…',0);
      const alreadyConnected=await knownRuntimePorts().catch(()=>null);
      const prepared=await prepare();
      writing=true;
      await flash(port,prepared.main,(message,value)=>report(message,0.58*value));
      writing=false;
      pending=prepared.components;
      stage(1);
      setActivity('等待重启');
      report('主固件已写入。保持 USB 连接，等待设备进入正常模式。若仍停在 DFU，请正常关机开机。',0.58);
      const ready=alreadyConnected?.length===0?await waitForRuntime().catch(()=>null):null;
      if(ready)await finishInstall(ready);
      else waitForPermission('请正常开机并授权同一台 K10。网页会接着安装字库和所选 App。');
    }catch(e){
      report(e.name==='NotFoundError'?'已取消选择端口。':e.message);
      release();
    }
  };
  $('reset').onclick=()=>{selected.clear();catalog.defaultApps.forEach(id=>selected.add(id));opts.clear();imported=null;$('bundleName').textContent='选择通透工作台生成的整包 BIN';render();};
  function filter(chosen){
    chosenOnly=chosen;render(true);
  }
  $('allApps').onclick=()=>filter(false);
  $('chosenApps').onclick=()=>filter(true);
  for(const k of ['search','category','source'])$(k).oninput=()=>render(true);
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
}
