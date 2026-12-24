"""Finish the demo from MicroPreview's --film output. Changes levels only."""
from pathlib import Path
import json,re,subprocess

project=Path(__file__).resolve().parents[1]
folder=project/'output/film'
product=project/'Marketing/Khan'
filename=product/'MEGATUBELAS-Gain-ghis-Khan'
frames=[54,54,54,54,54,69,69,139,54]
n=sum(frames)
assert (folder/'frames.bgra').stat().st_size==1320*1320*n*4

def command(args):
    p=subprocess.run(args,cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    if p.returncode:
        raise RuntimeError(p.stderr[-1000:])
    return p.stderr

def measure(path):
    stderr=command(['ffmpeg','-hide_banner','-i',str(path),'-af','ebur128=peak=true','-f','null','-'])
    return [float(re.findall(p,stderr)[-1]) for p in (r'I:\s+(-?[0-9.]+) LUFS',r'Peak:\s+(-?[0-9.]+) dBFS')]

paths=[f'pass-{i}.wav' for i in range(len(frames))]
levels=[measure(f) for f in paths]
target=min(-15,min(i-p-2.0 for i,p in levels))
lines=[]
for i,(lufs,peak) in enumerate(levels):
    dur=frames[i]/30
    ending=.15 if i==len(frames)-1 else .018
    gain=round(target-lufs,2)
    command(['ffmpeg','-y','-v','error','-i',paths[i],'-af',
             f'volume={gain}dB,afade=t=in:st=0:d=0.002,afade=t=out:st={dur-ending}:d={ending}',
             '-c:a','pcm_s24le',f'level-{i}.wav'])
    new=measure(f'level-{i}.wav')
    print(i,lufs,peak,'trim',gain,'final',new,flush=True)
    assert abs(new[0]-target)<=.3 and new[1]<-1
    lines.append(f"file 'level-{i}.wav'\n")
(folder/'cuts.txt').write_text(''.join(lines))
command(['ffmpeg','-y','-v','error','-f','concat','-safe','1','-i','cuts.txt','-c:a','pcm_s24le',str(filename.with_suffix('.wav'))])
command(['ffmpeg','-y','-v','error','-f','rawvideo','-pixel_format','bgra','-s','1320x1320','-framerate','30','-i','frames.bgra',
         '-i',str(filename.with_suffix('.wav')),'-filter:v','scale=1320:1320:out_color_matrix=bt709:out_range=tv,format=yuv420p',
         '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-c:v','libx264','-preset','medium','-crf','15','-g','45',
         '-c:a','aac','-b:a','256k','-movflags','+faststart','-metadata','title=MEGATUBELAS · Gain-ghis Khan',
         '-metadata','artist=Pixel Records',str(filename.with_suffix('.mp4'))])
p=filename.with_suffix('.mp4')
command(['ffmpeg','-v','error','-xerror','-i',str(p),'-f','null','-'])
data=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(p)]))
v,a=data['streams']
assert v['codec_name']=='h264' and a['codec_name']=='aac' and int(v['nb_frames'])==n
assert abs(float(a['duration'])-float(v['duration']))<.002
print(n,'frames',p.stat().st_size,'bytes',measure(p),'LUFS and dBTP')
