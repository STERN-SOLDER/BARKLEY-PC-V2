"""Desktop alternative to the web converter; requires FFmpeg in PATH."""
from pathlib import Path
import argparse,shutil,subprocess,tempfile,sys

def arguments(source,target,fps=15,quality=5,start=0,duration=None):
 args=['ffmpeg','-hide_banner','-y']
 if start:args+=['-ss',str(start)]
 args+=['-i',str(source)]
 if duration:args+=['-t',str(duration)]
 return args+['-map','0:v:0','-map','0:a:0?','-sn','-dn','-map_metadata','-1','-vf',f'scale=320:240:force_original_aspect_ratio=decrease:force_divisible_by=2,pad=320:240:(ow-iw)/2:(oh-ih)/2:black,setsar=1,fps={fps}','-c:v','mjpeg','-q:v',str(quality),'-huffman','default','-pix_fmt','yuvj420p','-c:a','pcm_s16le','-ar','22050','-ac','1','-f','avi',str(target)]
def main():
 p=argparse.ArgumentParser(description='Convert a video with sound for STERN Video player')
 p.add_argument('source',type=Path);p.add_argument('output',type=Path);p.add_argument('--fps',type=int,choices=[10,15],default=15);p.add_argument('--quality',type=int,choices=[3,5,8],default=5);p.add_argument('--start',type=float,default=0);p.add_argument('--duration',type=float);p.add_argument('--replace',action='store_true');a=p.parse_args()
 if not shutil.which('ffmpeg'):p.error('Install FFmpeg and add it to PATH first.')
 if not a.source.is_file():p.error('Source video does not exist.')
 if a.output.suffix.lower()!='.avi' or a.output.resolve()==a.source.resolve():p.error('Choose a different .avi output path.')
 if a.output.exists() and not a.replace:p.error('Output exists; use --replace to overwrite it.')
 if a.start<0 or (a.duration is not None and a.duration<=0):p.error('Choose a non-negative start and positive duration.')
 a.output.parent.mkdir(parents=True,exist_ok=True)
 with tempfile.TemporaryDirectory(prefix='stern-convert-',dir=a.output.parent) as d:
  result=Path(d)/'video.avi';subprocess.run(arguments(a.source,result,a.fps,a.quality,a.start,a.duration),check=True)
  if result.stat().st_size>512*1024*1024:p.error('Output exceeds512MB; select a shorter clip using --start and --duration.')
  result.replace(a.output)
 print('Ready:',a.output,'— copy to /videos on microSD.')
if __name__=='__main__':main()
