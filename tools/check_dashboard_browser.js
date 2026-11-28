// Local browser QA only. Start tools/preview_server.py first; no device access.
const assert=require('node:assert/strict');
const path=require('node:path');
let playwright;
try{playwright=require('playwright');}catch{
  playwright=require('C:/Users/53360/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright');
}
(async()=>{
  const browser=await playwright.chromium.launch({headless:true,channel:'msedge'});
  try{
    const page=await browser.newPage({viewport:{width:1440,height:1100},deviceScaleFactor:1});
    const errors=[],requests=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('request',r=>{if(r.method()==='POST')requests.push({url:new URL(r.url()).pathname,body:r.postData()});});
    await page.route('**/*',route=>new URL(route.request().url()).hostname==='127.0.0.1'?route.continue():route.abort());
    await page.goto('http://127.0.0.1:8765/');
    await page.getByText('家庭网络在线',{exact:true}).waitFor();
    await page.waitForFunction(()=>{
      const c=document.getElementById('frame'),ctx=c.getContext('2d');
      return [...ctx.getImageData(0,0,c.width,c.height).data].some((v,i)=>i%4!==3&&v>0);
    });
    assert(await page.locator('#quickBrightness').isDisabled(),'Knob must pause dashboard slider');
    await page.screenshot({path:path.join(__dirname,'../build/dashboard-desktop.png'),fullPage:true});
    for(const [id,title]of [['display','显示与轮播'],['weather','天气与空气'],['schedule','定时计划'],['custom','像素画布'],['hardware','灯板设置'],['network','网络与设备'],['apple','Apple 家庭'],['overview','设备概览']]){
      await page.locator(`[data-tab="${id}"]`).click();
      assert(await page.locator(`#${id}`).isVisible());
      assert.equal(await page.locator('#pageTitle').textContent(),title);
      assert.equal(await page.locator('section:visible').count(),1);
    }
    await page.locator('[data-power="off"]').click();
    await page.waitForFunction(()=>document.getElementById('quickPowerValue').textContent==='已关闭');
    await page.locator('[data-power="auto"]').click();
    await page.getByRole('button',{name:'改用网页亮度',exact:true}).click();
    await page.waitForFunction(()=>!document.getElementById('quickBrightness').disabled);
    await page.locator('#quickBrightness').evaluate(input=>{input.value='64';input.dispatchEvent(new Event('input',{bubbles:true}));input.dispatchEvent(new Event('change',{bubbles:true}));});
    await page.waitForFunction(()=>document.getElementById('quickBrightnessValue').textContent==='50%');
    await page.getByRole('button',{name:'改用旋钮控制',exact:true}).click();
    await page.waitForFunction(()=>document.getElementById('quickBrightness').disabled);
    assert(requests.some(r=>r.url==='/api/power'&&JSON.parse(r.body).state==='off'));
    assert(requests.some(r=>r.url==='/api/config'&&JSON.parse(r.body).brightness===64));
    await page.setViewportSize({width:390,height:844});
    await page.locator('[data-tab="overview"]').click();
    for(const id of ['overview','display','weather','schedule','custom','hardware','network','apple']){
      await page.locator(`[data-tab="${id}"]`).click();
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth+1),`Mobile overflow: ${id}`);
    }
    await page.locator('[data-tab="overview"]').click();
    await page.waitForFunction(()=>document.getElementById('toast').textContent==='');
    await page.screenshot({path:path.join(__dirname,'../build/dashboard-mobile.png'),fullPage:true});
    await page.locator('[data-tab="apple"]').click();
    await page.screenshot({path:path.join(__dirname,'../build/apple-home-plan-mobile.png'),fullPage:true});
    assert.equal(errors.length,0,errors.join('\n'));
    await page.close();
    console.log('PASS: desktop/mobile tabs, no mobile overflow, live frame, power, knob/web brightness ownership, config payloads and zero browser errors');
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
