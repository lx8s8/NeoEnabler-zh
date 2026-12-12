// Game search: filters by name or title ID, ignoring case and accents; shows the no-match notice.
const assert=require('node:assert/strict'),vm=require('node:vm'),fs=require('node:fs');
const listeners={};const games=[{dataset:{search:'Bloodborne™ CUSA00900'},hidden:false},{dataset:{search:'Pokémon Café CUSA99999'},hidden:false}];
const none={hidden:true};
const missing={dataset:{search:'血源 MOD CUSA03023'},hidden:false};
games.push(missing);
const other={querySelector:()=>missing.hidden?null:missing,hasAttribute:()=>false};
const document={addEventListener:(n,f)=>{listeners[n]=f;},querySelectorAll:q=>q==='article.game'?games:[],
    getElementById:id=>id==='no-match'?none:id==='other-games'?other:null};
vm.runInNewContext(fs.readFileSync('assets/panel.js','utf8'),{document,window:{},URLSearchParams,fetch:()=>{},alert:()=>{}});
listeners.DOMContentLoaded();
const type=v=>listeners.input({target:{id:'game-search',value:v}});
type('blood');assert(!games[0].hidden&&games[1].hidden&&none.hidden);
assert(other.hidden);
type('cusa03023');assert(!other.hidden&&other.open&&!missing.hidden&&none.hidden);
type('血源');assert(other.open&&!missing.hidden);
type('cusa999');assert(games[0].hidden&&!games[1].hidden);
type('pokemon cafe');assert(!games[1].hidden);
type('zzz');assert(games[0].hidden&&games[1].hidden&&!none.hidden);
type('');assert(!games[0].hidden&&!games[1].hidden&&none.hidden);
assert(!other.open&&!other.hidden);
console.log('PASS game search by name or title ID, case and accent insensitive, no-match notice');
