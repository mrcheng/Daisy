"""Compare the original browser's actual preset clicks to native PCM."""
from pathlib import Path
import array
import base64
import math
import subprocess
import tempfile
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
out = root / 'windows/out'
def original(file):
    return subprocess.check_output(['git', 'show', 'b30cce1:preview/kicki/'+file], cwd=root)

def capture():
    with tempfile.TemporaryDirectory() as tmp, sync_playwright() as pw:
        for name in ['index.html','oled.js','kicki.css','memory-report.js']:
            (Path(tmp)/name).write_bytes(original(name))
        browser = pw.chromium.launch(channel='chrome',headless=True)
        page = browser.new_page()
        page.add_init_script('''{
          const start = AudioBufferSourceNode.prototype.start;
          AudioBufferSourceNode.prototype.start = function(...args) {
            const data = new Uint8Array(this.buffer.getChannelData(0).buffer);
            let text = '';
            for (let i=0; i<data.length; i+=8192)
                text += String.fromCharCode(...data.subarray(i,i+8192));
            window.hit = {data:btoa(text),rate:this.buffer.sampleRate};
            start.apply(this,args);
          };
        }''')
        page.goto((Path(tmp)/'index.html').as_uri())
        for i in range(6):
            page.evaluate('window.hit=null')
            page.locator('.rack-preset-button').nth(i).click(timeout=4000)
            page.wait_for_function('window.hit!==null',timeout=4000)
            result=page.evaluate('window.hit')
            print(i+1,result['rate'],page.evaluate('''() => {
                const s=currentSettings(), p=COMPILED_PRESET_BANK[state.activePresetIndex].settings;
                return Object.keys(s).filter(k=>s[k]!==p[k]).map(k=>[k,p[k],s[k]]);
            }'''))
            assert result['rate']==48000
            (out/f'chrome{i}.raw').write_bytes(base64.b64decode(result['data']))
        browser.close()

def compare():
    data = subprocess.check_output([out/'check.exe'])
    for i in range(6):
        ref = array.array('f',(out/f'chrome{i}.raw').read_bytes())
        pcm = array.array('f',data[i*192000:(i+1)*192000])
        ref.extend([0.]*(len(pcm)-len(ref)))
        snr = 10*math.log10(sum(x*x for x in ref)/sum((x-y)**2 for x,y in zip(ref,pcm)))
        print(i+1,'SNR',round(snr,1),'peak',round(max(map(abs,ref)),4),round(max(map(abs,pcm)),4))
if __name__ == '__main__':
    capture()
    compare()
