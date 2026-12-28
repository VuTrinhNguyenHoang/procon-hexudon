"""D3 interactive checks, all measured panels, hypothetical rankings, motion."""
import os
from pathlib import Path
from playwright.sync_api import sync_playwright

with sync_playwright() as w:
    browser=w.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
    page=browser.new_page(viewport=dict(width=1366,height=768))
    page.set_default_timeout(5000)
    errors=[]
    page.on('pageerror',lambda e: errors.append(str(e)))
    url=Path(__file__).with_name('index.html').resolve().as_uri()
    page.goto(url+'#mode=lab&seed=906&day=1&chapter=7&step=3')
    click=page.click
    js=page.evaluate
    assert not errors, errors
    assert 'ID 2' in page.inner_text('.result')
    if os.getenv('PREVIEW'):
        page.wait_for_timeout(420)
        page.screenshot(path='race.jpg',quality=88,full_page=True)
    assert '151.75' in page.inner_text('.stats')
    page.clock.install()
    click('#autoSteps')
    page.clock.fast_forward(6100)
    assert js('phase===3 && !guided')
    click('#autoSteps')
    assert js('chapter===0 && phase===0 && guided>0')
    click('[data-chapter="6"]')
    assert not js('guided')
    click('[data-phase="2"]')
    click('#nextStep')
    click('[data-block="5"]')
    click('[data-block="9"]')
    assert 'Giả định' in page.inner_text('.result')
    click('#restoreSamples')
    assert '154.75' in page.inner_text('.result')
    for i in (0,1,2,3,4,5,6):
        click(f'[data-chapter="{i}"]')
        for j in range(4):
            click(f'[data-phase="{j}"]')
            assert js('chapter')==i and js('phase')==j
            assert 'undefined' not in page.inner_text('#lesson')
            if os.getenv('PREVIEW') and (i,j) in [(0,3),(4,2),(1,1),(3,3)]:
                page.wait_for_timeout(470)
                page.screenshot(path=f'panel-{i}.jpg',quality=82,full_page=True)
    click('[data-chapter="0"]')
    click('[data-phase="3"]')
    click('[data-width="1"]')
    assert '44' in page.inner_text('.stats')
    click('[data-width="2"]')
    assert '47' in page.inner_text('.stats')
    click('[data-chapter="1"]')
    click('[data-phase="2"]')
    page.fill('#temp','0.05')
    assert 'Giữ A' in page.inner_text('.stats')
    page.fill('#temp','0.56')
    assert 'Nhận B' in page.inner_text('.stats')
    click('[data-chapter="4"]')
    click('[data-phase="3"]')
    click('[data-worker="18"]')
    assert '47%' in page.inner_text('.stats')
    click('[data-chapter="5"]')
    click('[data-phase="2"]')
    click('[data-op="14"]')
    assert 'Relay' in page.inner_text('.stats')
    click('#case906')
    assert js('seed===906 && day===0 && chapter===6 && phase===2')
    for width,height in [(1366,768),(1024,768),(390,844)]:
        page.set_viewport_size(dict(width=width,height=height))
        count=js("""()=>{
          let count=0;
          for(const s of [901,906]){
            seed=s;
            for(let d=0;d<7;d++){
              day=d;tick=0;updateDay();
              const trace=DATA.traces[s][d];
              for(let i=0;i<2&&d<6;i++){
                const winner=rank(trace.race[i],new Set(),trace.forecast1)[0];
                if(winner.id!==trace.winners[i])throw Error('race');
              }
              for(chapter=0;chapter<7;chapter++)for(phase=0;phase<4;phase++){
                showLesson();
                if(document.body.scrollWidth>innerWidth || /undefined|NaN/.test($('lesson').innerText))throw Error([s,d,chapter,phase].join(','));
                count++;
              }
            }
          }
          return count;
        }""")
        assert count==392
        print(width,count,'states')
    click('#replayMode')
    page.set_viewport_size(dict(width=1366,height=768))
    click('[data-day="0"]')
    # Start at an actual multi-tick departure, never assume car 1 moves at t=0.
    js("seek(0,current.legs[0][0].findIndex(x=>x && x.end-x.start>1))")
    click('#play')
    motion=js("""async()=>{
       const times=[],samples=[];
       for(let i=0;i<25;i++){
          const t=await new Promise(requestAnimationFrame);
          times.push(t);
          samples.push([tick,markers[0].x,markers[0].y,snapshot[0].pos[0]]);
       }
       return [times,samples];
    }""")
    click('#play')
    times,frames=motion
    assert any(a[0]==b[0] and a[1:3]!=b[1:3] and a[3]==b[3] for a,b in zip(frames,frames[1:])),frames
    print('25 frames, ms',round(times[-1]-times[0]))
    assert not errors, errors
    browser.close()
    print('D3 OK')
