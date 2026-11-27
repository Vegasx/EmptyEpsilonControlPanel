const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const { spawn } = require('node:child_process');
const root = __dirname;
const artifact = name => path.join(root, 'artifacts', name);
const run = (exe,args) => new Promise((resolve,reject) => {
  const p=spawn(exe,args,{cwd:root,windowsHide:true,stdio:['ignore','pipe','pipe']});let output='';
  p.stdout.on('data',c=>output+=c);p.stderr.on('data',c=>output+=c);
  p.on('error',reject);p.on('exit',code=>code===0?resolve(output):reject(Error(`Exit ${code}: ${output}`)));
});
async function fixture(mode) {
  let active=0,maxActive=0;const received=[];
  const server=http.createServer((req,res)=>{
    ++active;maxActive=Math.max(active,maxActive);let data='';
    req.on('data',c=>data+=c);req.on('end',()=>{
      received.push(JSON.parse(data));
      setTimeout(()=>{--active;res.writeHead(mode==='fail'?503:204).end();},mode==='timeout'?5000:mode==='slow'?150:15);
    });
  });
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const url=`http://127.0.0.1:${server.address().port}/tactical`;
  try {
    const file=artifact(`network-${mode}.json`);
    const failing=mode==='fail'||mode==='timeout';
    await run(path.join(root,'build','network-test.exe'),[url,failing?'fail':'ok',file]);
    const result=JSON.parse(fs.readFileSync(file,'utf8'));
    if(!result.passed || maxActive!==1 || received.length!==(failing?1:result.accepted))throw Error(`${mode}: count or concurrency mismatch`);
    if(received.some((c,i)=>c.sequence!==i+1||c.action!=='fire'||c.session!=='loopback-test'))throw Error(`${mode}: lost or reordered command`);
    if(result.accepted>33||result.rejected===0)throw Error(`${mode}: queue was not bounded`);
    return {...result,maxInFlight:maxActive,received:received.length};
  } finally {await new Promise(resolve=>server.close(resolve));}
}
(async()=>{
  fs.mkdirSync(path.join(root,'artifacts'),{recursive:true});
  const core=JSON.parse(await run(path.join(root,'build','core-tests.exe'),[]));fs.writeFileSync(artifact('core-verification.json'),JSON.stringify(core,null,2));
  const network={};for(const mode of ['normal','slow','fail','timeout'])network[mode]=await fixture(mode);
  fs.writeFileSync(artifact('network-verification.json'),JSON.stringify({passed:true,...network},null,2));
  const exe=path.join(root,'dist','Epsilon-Tactical-win-x64','Epsilon Tactical.exe');
  await run(exe,['--verify',artifact('ui-verification.json'),'--screenshot',artifact('tactical-panel.png')]);
  const ui=JSON.parse(fs.readFileSync(artifact('ui-verification.json'),'utf8'));if(!ui.passed)throw Error(JSON.stringify(ui));
  fs.writeFileSync(artifact('verification.json'),JSON.stringify({passed:true,core,ui,network},null,2));
  console.log(JSON.stringify({passed:true,coreChecks:core.checks,uiChecks:ui.checks,pixelComparisons:ui.pixelComparisons,networkModes:Object.keys(network)}));
})().catch(e=>{console.error(e);process.exitCode=1;});
