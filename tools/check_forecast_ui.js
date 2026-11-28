// Exercise the actual device-page formatting; no firmware build or API calls.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '..');
const script = fs.readFileSync(path.join(root, 'web/index.html'), 'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
new vm.Script(script);
const context = vm.createContext({ settings: {city:'顺德'}, automaticTimeError:'' });
vm.runInContext(script.slice(script.indexOf('function weatherName('), script.indexOf('function airSummary(')), context);
vm.runInContext(script.slice(script.indexOf('function automaticStatus('), script.indexOf('function dashboardSummary(')), context);
const weather = {valid:true,temp:30,code:0,humidityValid:true,humidity:62,ageSeconds:60,
  forecastValid:true,forecastReady:true,forecastTomorrow:false,forecastLabel:'今日预报',
  day:'2026-10-17',low:25,high:33,dailyCode:0,
  tomorrow:{valid:true,date:'2026-10-18',low:21,high:27,code:61}};
let result = context.weatherSummary({weather});
assert(result.includes('实时 晴 30°C · 实时湿度 62%'));
assert(result.includes('今日预报（2026-10-17）：晴 · 25～33°C'));
assert(result.includes('明日预报（2026-10-18）：雨 · 21～27°C'));
const night = {...weather,forecastTomorrow:true,forecastLabel:'明日预报',day:'2026-10-18',low:21,high:27,dailyCode:61};
result = context.weatherSummary({weather:night});
assert(result.includes('实时 晴 30°C · 实时湿度 62%'));
assert(result.includes('明日预报（2026-10-18）：雨 · 21～27°C'));
assert(!result.includes('今日预报'));
assert.equal(result.match(/明日预报/g).length,1,'No duplicate tomorrow line at night');
const missing = {...night,forecastValid:false,forecastReady:false,low:undefined,high:undefined};
result = context.weatherSummary({weather:missing});
assert(result.includes('明日预报（2026-10-18）：该日期预报尚未就绪'));
assert(!result.includes('NaN') && !result.includes('undefined'));
assert(context.automaticStatus({timeValid:true,connected:true,weather:missing}).includes('所选日期的预报尚未就绪'));
assert(context.weatherSummary({weather:{...night,stale:true}}).includes('OLD 过期缓存'));
assert(context.weatherSummary({weather:{valid:false},weatherBusy:true}).includes('正在更新'));
console.log('PASS: separate live conditions / dated daily forecasts, day/night labels, missing forecasts, stale-cache status and no NaN values');
