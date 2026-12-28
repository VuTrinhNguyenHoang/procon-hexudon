"""Optional offline UI regression checks. Run after build.py."""
import os
from pathlib import Path
from playwright.sync_api import sync_playwright

with sync_playwright() as w:
    browser=w.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
    p=browser.new_page(viewport=dict(width=1366,height=768))
    errors=[]
    p.on('pageerror',lambda e: errors.append(str(e)))
    p.goto(Path(__file__).with_name('index.html').resolve().as_uri())
    p.wait_for_timeout(150)
    assert not errors, errors
    p.set_default_timeout(2500)
    if os.getenv('PREVIEW'):
        p.screenshot(path=os.environ['PREVIEW'],quality=80)
    for width,height in [(1366,768),(1280,720),(1024,768),(768,980),(390,850)]:
        p.set_viewport_size(dict(width=width,height=height))
        p.wait_for_timeout(80)
        print(width,p.evaluate("['stage','labels','fleet','player'].map(id=>{const e=document.querySelector('#'+id)||document.querySelector('.'+id);return [e.clientWidth,e.clientHeight,e.scrollHeight]})"))
        assert p.evaluate('document.body.scrollWidth<=innerWidth')
        assert p.locator('#map').bounding_box()['height']>275
    p.set_viewport_size(dict(width=1366,height=768))
    for seed,final in [(901,[157,158]),(906,[161,156])]:
        p.click(f'[data-seed="{seed}"]')
        for i in range(7):
            p.click(f'[data-end="{i}"]')
            assert p.evaluate('tick===total && snapshot.every((s,i)=>String(s.score)===String(current.scores[i]))')
        assert p.evaluate("snapshot.map(s=>s.score[1])")==final
    p.click('[data-day="0"]')
    assert p.evaluate('tick===0')
    p.click('#prev')
    p.click('#next')
    assert p.evaluate('tick===1')
    p.keyboard.press('End')
    p.click('#next')
    assert p.evaluate('day===1 && tick===0')
    p.click('#prev')
    assert p.evaluate('day===0 && tick===64')
    p.click('[data-team="1"]')
    p.click('[data-car="4"]')
    assert p.evaluate('team===1 && car===4')
    p.click('[data-label="22"]')
    assert p.evaluate('label===22 && car===-1')
    p.click('[data-tab="1"]')
    p.click('[data-event="0"]')
    assert p.evaluate('tick===current.events[team][0].t')
    p.click('[data-layer="3"]')
    p.click('#plus')
    assert p.evaluate('zoom>1 && !layers[3]')
    p.click('#reset')
    p.click('#play')
    p.wait_for_timeout(650)
    p.click('#play')
    assert p.evaluate('!timer && tick>current.events[team][0].t')
    p.click('#help')
    assert p.locator('dialog').is_visible()
    p.keyboard.press('Escape')
    p.goto(Path(__file__).with_name('index.html').resolve().as_uri()+'#seed=906&day=1&tick=0')
    p.reload()
    assert p.evaluate('seed===906 && day===0 && tick===0')
    p.click('[data-tab="1"]')
    p.evaluate('''()=>{
      for(const id of [901,906]){
        seed=id;
        for(let i=0;i<7;i++){
          seek(i,0);
          for(let j=0;j<2;j++){
            const fs=current.info[j];
            if(fs.some(s=>s.fuel.some(f=>f<0||f>100)))throw Error('fuel');
            if(String(fs.at(-1).score)!==String(current.scores[j]))throw Error('score');
          }
          for(const e of current.events[0].filter(e=>e.type==='fuel')){
            if(current.info[0][e.t].fuel[e.id]!==100)throw Error('refill');
          }
        }
      }
    }''')
    p.click('[data-day="3"]')
    i=p.evaluate("current.events[team].findIndex(e=>e.type==='fuel')")
    assert i>=0
    p.click(f'[data-event="{i}"]')
    assert p.evaluate("snapshot[team].fuel[car]===100")
    p.click('[data-layer="0"]')
    assert p.evaluate('markers.length===7')
    p.click('[data-layer="0"]')
    assert p.evaluate('markers.length===14')
    p.locator('#tick').fill('22')
    assert p.evaluate('tick===22')
    p.locator('#map').hover()
    assert p.locator('#tip').is_visible()
    assert not errors, errors
    print("Browser checks passed")
    browser.close()
