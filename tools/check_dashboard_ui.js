// Test dashboard formatting and state semantics with no device or network.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
const script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
new vm.Script(script);
const context=vm.createContext({});
vm.runInContext(script.slice(script.indexOf('function weatherName('),script.indexOf('function weatherSummary(')),context);
vm.runInContext(script.slice(script.indexOf('function dashboardSummary('),script.indexOf('let dashboardKnobEnabled=')),context);
const model=s=>JSON.parse(JSON.stringify(context.dashboardSummary(s)));
let d=model({});
for(const m of Object.values(d.metrics)){assert.equal(m.value,'—');assert.equal(m.unit,'');}
assert(!JSON.stringify(d).match(/NaN|undefined/));
d=model({weather:{valid:true,temp:0,humidityValid:true,humidity:0,forecastValid:true,low:-12,high:-2,dailyCode:71,forecastTomorrow:true,day:'2026-10-19',ageSeconds:120,tomorrow:{valid:true,low:-12,high:-2,code:71}},airQuality:{valid:true,aqiValid:true,aqi:0,pm25Valid:true,pm25:0,label:'优'}});
assert.equal(d.metrics.Temperature.value,0);assert.equal(d.metrics.Humidity.value,0);
assert.equal(d.metrics.Air.value,0);assert.equal(d.metrics.Pm25.value,'0.0');
assert.equal(d.forecast.heading,'明日预报');assert.equal(d.forecast.range,'-12° ～ -2°');
assert(d.forecast.tomorrow.includes('雪'));assert.equal(d.forecast.age,'2 分钟前更新');
d=model({weather:{valid:true,temp:30,stale:true},airQuality:{enabled:false,valid:true,aqiValid:true,aqi:42}});
assert.equal(d.metrics.Temperature.state,'stale');assert.equal(d.metrics.Air.value,'—');
d=model({airQuality:{enabled:true,configured:false,valid:false}});assert.equal(d.metrics.Air.note,'请配置和风 API');
d=model({weatherBusy:true,airQuality:{enabled:false}});assert.equal(d.metrics.Air.note,'已停用');
d=model({weather:{valid:true,temp:23,humidityValid:false},airQuality:{valid:true,aqiValid:false,pm25Valid:false}});
assert.equal(d.metrics.Humidity.note,'暂无湿度数据');assert.equal(d.metrics.Air.note,'暂无中国 AQI');assert.equal(d.metrics.Pm25.note,'暂无 PM2.5 数据');
assert(html.includes('当前为方案说明，固件尚未启用 HomeKit 服务'));
assert(!html.includes('HAP://')&&!html.includes('X-HM://'),'Never show a fake pairing payload');
const ids=[...html.matchAll(/\bid="([^"]+)"/g)].map(m=>m[1]);
assert.equal(ids.length,new Set(ids).size);
console.log('PASS: dashboard missing / zero / stale data, negative forecasts, air-disabled / unconfigured states, unique controls and honest Apple Home status');
