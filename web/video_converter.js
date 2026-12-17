                                                                                     
const VideoConverter=(()=>{
 let engine=null,output=null,objectURL='',cancelled=false,active=false,sending=false,sourceName='video';
 const fileInput=$('videoInput'),progress=$('videoProgress');
 function controls(){const chosen=!!fileInput.files[0];$('convertVideo').disabled=!chosen||busy||active;$('sendVideo').disabled=!output||!deviceReady||busy||active;$('saveVideo').disabled=!output||active;$('cancelVideo').hidden=!active&&!sending;fileInput.disabled=busy||active;}
 function status(s,bad=false){message('videoStatus',s,bad);}
 async function script(url){await new Promise((resolve,reject)=>{let s=document.createElement('script');s.src=url;s.onload=resolve;s.onerror=()=>{s.remove();reject(Error('Cannot load the converter. Reconnect to STERN Wi-Fi. If it persists, reinstall the complete USB firmware package.'));};document.head.append(s);});}
 function clearOutput(){output=null;if(objectURL)URL.revokeObjectURL(objectURL);objectURL='';$('videoOutput').textContent='';controls();}
 async function load(){
  if(engine)return engine;status('Loading the built-in converter from your cyberdeck...');
  if(!window.FFmpegWASM)await script('/converter/ffmpeg.js');
  if(cancelled)throw Error('Conversion cancelled.');
  const ff=new FFmpegWASM.FFmpeg();engine=ff;
  ff.on('progress',({progress:p,time})=>{if(!active)return;progress.value=Math.max(0,Math.min(99,Math.round(p*100)));status('Converting video with sound: '+progress.value+'%');});
  await ff.load({coreURL:location.origin+'/converter/ffmpeg-core.js',wasmURL:location.origin+'/converter/ffmpeg-core.wasm'});await ff.createDir('/input');return ff;
 }
 function argumentsFor(name,fps,quality,start=0,length=7200){return [...(start?['-ss',String(start)]:[]),'-i',name,'-t',String(length),'-map','0:v:0','-map','0:a:0?','-sn','-dn','-map_metadata','-1','-vf','scale=320:240:force_original_aspect_ratio=decrease:force_divisible_by=2,pad=320:240:(ow-iw)/2:(oh-ih)/2:black,setsar=1,fps='+fps,'-c:v','mjpeg','-q:v',String(quality),'-huffman','default','-pix_fmt','yuvj420p','-c:a','pcm_s16le','-ar','22050','-ac','1','-fs','536000000','-f','avi','output.avi'];}
 function validate(bytes){const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),tag=at=>String.fromCharCode(...bytes.subarray(at,at+4));if(bytes.length<256||bytes.length>512*1024*1024||tag(0)!=='RIFF'||tag(8)!=='AVI '||d.getUint32(4,true)+8!==bytes.length)throw Error('Converted video is incomplete or exceeds512MB. Convert a shorter clip.');}
 async function convert(){if(busy||active)return;const file=fileInput.files[0];if(!file)return;if(!file.size){status('Choose a non-empty video.',true);return;}const start=Number($('videoStart').value),length=Number($('videoLength').value);if(!Number.isFinite(start)||start<0||!Number.isFinite(length)||length<=0||length>7200){status('Choose a valid start and clip length up to7200seconds.',true);return;}
  clearOutput();active=true;cancelled=false;progress.hidden=false;progress.value=0;controls();let ff,name,mounted=false;
  try{ff=await load();if(cancelled)throw Error('Conversion cancelled.');name='source'+(file.name.match(/\.[a-zA-Z0-9]{1,8}$/)?.[0]||'.video');sourceName=baseName(file.name)||'video';await ff.mount('WORKERFS',{files:[new File([file],name,{type:file.type})]},'/input');mounted=true;name='/input/'+name;
   status('Converting video and audio on this computer...');const code=await ff.exec(argumentsFor(name,Number($('videoFPS').value),Number($('videoQuality').value),start,length));if(cancelled)throw Error('Conversion cancelled.');if(code!==0)throw Error('This video codec could not be converted. Try the included desktop converter.');
   output=await ff.readFile('output.avi');validate(output);if(output.length>=535000000)throw Error('This clip exceeds the512MB playback limit. Choose a shorter clip length or10fps.');objectURL=URL.createObjectURL(new Blob([output],{type:'video/x-msvideo'}));progress.value=100;$('videoOutput').textContent=sourceName+'.avi / '+(output.length/1048576).toFixed(1)+'MB / MJPEG + PCM audio';status('Ready. Download the AVI or send it to /videos.');
  }catch(e){clearOutput();status(cancelled?'Conversion cancelled.':friendly(e),true);if(ff){ff.terminate();engine=null;}}
  finally{if(ff&&engine===ff){if(mounted)try{await ff.unmount('/input');}catch{}try{await ff.deleteFile('output.avi');}catch{}}active=false;controls();}
 }
 async function send(){if(!output||busy||active)return;busy=true;sending=true;filesCancel=false;setButtons();preferenceLock();filesLock();controls();progress.value=0;progress.hidden=false;$('cancelVideo').hidden=false;
  try{const name=sourceName+'.avi',file=new File([output],name,{type:'video/x-msvideo'});const hash=new FileSHA256();for(let at=0;at<output.length;at+=524288){if(filesCancel)throw Error('Transfer cancelled.');hash.update(output.subarray(at,at+524288));await new Promise(r=>setTimeout(r,0));}status('Sending '+name+' to /videos...');await uploadAny(file,'/videos/'+name,hash.digest(),$('replaceVideo').checked,'videoProgress');progress.value=100;status('Saved to microSD. Exit transfer mode and open Video player.');}
  catch(e){transferFailed();status(friendly(e),true);}finally{busy=false;sending=false;filesXHR=null;setButtons();preferenceLock();filesLock();controls();}
 }
 fileInput.onchange=()=>{clearOutput();status(fileInput.files[0]?'Video selected. Convert to preserve its audio track.':'');controls();};$('convertVideo').onclick=convert;$('sendVideo').onclick=send;
 $('saveVideo').onclick=()=>{if(!output)return;const a=document.createElement('a');a.href=objectURL;a.download=sourceName+'.avi';a.click();};
 $('cancelVideo').onclick=()=>{if(active){cancelled=true;if(engine){engine.terminate();engine=null;}}else if(busy){filesCancel=true;if(filesXHR)filesXHR.abort();}};
 controls();return {controls,argumentsFor,validate,running:()=>active};
})();
