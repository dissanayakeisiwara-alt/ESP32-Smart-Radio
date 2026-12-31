// Exercise the generated browser script and its real WebAssembly with a mock DOM.
const assert=require('node:assert/strict'),vm=require('node:vm');
const html=require('node:fs').readFileSync(__dirname+'/../preview/LCD_v1.0.html','utf8');
const script=html.split('<script>')[1].split('</script>')[0];
const elements=new Map();
const noop=()=>{};
function el(id){
  if(!elements.has(id))elements.set(id,{value:'',children:[],add:noop,insertAdjacentHTML:noop,
    style:{setProperty:noop},parentElement:{clientWidth:128},getContext:()=>({fillRect:noop})});
  return elements.get(id);
}
const context=vm.createContext({document:{getElementById:el,addEventListener:noop},
  window:{addEventListener:noop},location:{hostname:''},Option:function(){},
  getComputedStyle:()=>({paddingLeft:'0',paddingRight:'0'}),atob,performance,
  TextEncoder,setInterval:noop,structuredClone,assert});
const run=code=>vm.runInContext(code,context);
(async()=>{
  await run(script.slice(0,script.lastIndexOf('start().catch'))+'start()');
  run(`
    const pixel=(x,y)=>raw[16*y+(x>>3)]&(128>>(x%8));
    const lit=(x,y,w,h)=>{
      let count=0;
      for(let i=x;i<x+w;i++)for(let j=y;j<y+h;j++)if(pixel(i,j))count++;
      return count;
    };
    const original=$('title').value;
    skip(1);ms+=100;draw();
    assert($('title').value===original && !lit(33,36,36,7));
    turn(-1);turn(-1);ms+=149;draw();
    assert($('title').value===original && !lit(33,36,36,7));
    ms++;draw();
    assert(!pendingTrack && $('title').value===tracks[2][0] && $('artist').value===tracks[2][1]);
    assert(elapsed===0 && ms===250 && !lit(33,36,36,7));
    play();assert(lit(33,36,36,7)>0);play();
    $('title').value='Extremely long title '.repeat(5);
    $('artist').value='Long artist '.repeat(8);
    $('duration').value=7200;elapsed=3661000;draw();
    assert(lit(0,45,42,7)>0 && lit(86,45,42,7)>0);
    assert(lit(44,48,40,2)===80 && lit(44,47,40,1)===3);
    assert(lit(0,52,128,1)===0 && lit(0,53,128,11)>0);
    $('duration').value=0;draw();assert(!lit(44,45,84,7));
    $('estimate').checked=true;paused=true;draw();assert(lit(110,36,18,7)>0);
    $('paired').checked=false;$('paired').onchange();assert(linkNotice.title==='Disconnected');
    $('paired').checked=true;$('paired').onchange();
    const deadline=linkNotice.start;
    $('peer').value='A phone with a very long name';draw();
    assert(linkNotice.start===deadline && linkNotice.line===$('peer').value);
    for(let i=1;i<=8;i++){
      $('editor').selectedIndex=i;$('editor').value='Test';$('editor').onchange();
      assert(!linkNotice && popup);
      turn(-100);turn(100);
      if(i<=7)assert(lit(8,8,112,1)===112);
      toggleMenu();assert(!popup);
    }
    $('editor').selectedIndex=1;$('editor').onchange();turn(100);ok();
    assert(saved[0]===10);toggleMenu();
    $('editor').selectedIndex=5;$('editor').onchange();
    for(let n=0;n<5;n++)ok();
    assert(popup.title==='Save');ok();assert(popup.kind===Kind.success);
  `);
  console.log('WebAssembly preview checks passed');
})().catch(error=>{console.error(error);process.exitCode=1});
