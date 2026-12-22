/* Shared chrome for the Malee mockup. Injects shop/social links, site nav, footer, and EN/TH labels. */
(function(){
  var LINKS=[
    {id:'shopee',href:'https://shopee.co.th/malee_officialstore',label:'Shopee',img:'assets/site/shopee.webp'},
    {id:'lazada',href:'https://www.lazada.co.th/tag/malee-store/',label:'Lazada',img:'assets/site/lazada.webp'},
    {id:'facebook',href:'https://www.facebook.com/MaleeSociety/',label:'Facebook',img:'assets/site/facebook.webp'},
    {id:'line',href:'https://line.me/R/ti/p/@174cphoo',label:'LINE',img:'assets/site/line.webp'},
    {id:'tiktok',href:'https://www.tiktok.com/@malee_onlinestore',label:'TikTok',img:'assets/site/tiktok.webp'}
  ];
  var NAV=[
    {href:'index.html',en:'Home',th:'หน้าแรก',id:'home'},
    {href:'products.html',en:'Product',th:'ผลิตภัณฑ์',id:'product'},
    {href:'about.html',en:'About Malee',th:'เกี่ยวกับมาลี',id:'about'},
    {href:'decode.html',en:"Decode Nature's Secret",th:'ถอดรหัสความลับธรรมชาติ',id:'decode'},
    {href:'creations.html',en:'The Creations',th:'เดอะ ครีเอชั่นส์',id:'creations'},
    {href:'international.html',en:'International',th:'ธุรกิจระหว่างประเทศ',id:'international'},
    {href:'contact.html',en:'Contact Us',th:'ติดต่อเรา',id:'contact'}
  ];
  function lang(){return (document.documentElement.lang||localStorage.getItem('mpsLang')||'en')==='th'?'th':'en'}
  function shopHTML(){
    return LINKS.map(function(l){
      return '<a data-shop="'+l.id+'" href="'+l.href+'" target="_blank" rel="noopener noreferrer"><img src="'+l.img+'" alt=""><span>'+l.label+'</span></a>';
    }).join('');
  }
  function mountShop(){
    var el=document.getElementById('shopbar');
    if(!el) return;
    el.className='shopbar';
    el.innerHTML='<span class="lbl" data-site="shopFollow">Shop &amp; Follow</span><div class="chs">'+shopHTML()+'</div>';
  }
  function mountNav(){
    var el=document.getElementById('sitenav');
    if(!el) return;
    var page=document.body.getAttribute('data-page')||'';
    el.className='sitenav';
    el.setAttribute('aria-label','Site');
    el.innerHTML=NAV.map(function(n){
      return '<a href="'+n.href+'" data-nav="'+n.id+'"'+(n.id===page?' class="on" aria-current="page"':'')+'>'+(lang()==='th'?n.th:n.en)+'</a>';
    }).join('')+'<a href="https://www.masofficial.com" target="_blank" rel="noopener noreferrer" data-nav="innovation">Innovation</a>';
    var on=el.querySelector('a.on');
    if(on&&(on.offsetLeft<el.scrollLeft||on.offsetLeft+on.offsetWidth>el.scrollLeft+el.clientWidth)) el.scrollLeft=Math.max(0,on.offsetLeft-12);
  }
  function mountFoot(){
    var el=document.getElementById('sitefoot');
    if(!el) return;
    var th=lang()==='th';
    el.className='sitefoot';
    el.innerHTML='<div class="grid"><div><h2>Malee</h2><p>'+(th?'ม็อกอัปแนวคิดสำหรับมาลี · ไม่ใช่เว็บไซต์ทางการ · ไม่มีราคา':'Concept mockup for Malee · not the official website · no prices')+'</p><div class="mini-shop">'+LINKS.map(function(l){return '<a data-shop="'+l.id+'" href="'+l.href+'" target="_blank" rel="noopener noreferrer">'+l.label+'</a>'}).join('')+'</div></div>'+
      '<div><h2>'+(th?'ติดต่อ':'Contact')+'</h2><p>+66(2) 080 7899<br>maleegroup@malee.co.th<br>Malee Group Public Company Limited<br>401/1 Phaholyothin Road, Lam Luk Ka, Pathumthani 12130, Thailand</p></div>'+
      '<div><h2>'+(th?'หน้าเว็บ':'Pages')+'</h2><ul>'+NAV.map(function(n){return '<li><a href="'+n.href+'">'+(th?n.th:n.en)+'</a></li>'}).join('')+'</ul></div></div>'+
      '<div class="legal">'+
      '<a href="https://www.malee.co.th/policy/privacy" target="_blank" rel="noopener noreferrer">'+(th?'นโยบายคุ้มครองข้อมูลส่วนบุคคล':'Privacy Policy')+'</a>'+
      '<a href="https://www.malee.co.th/policy/cookie" target="_blank" rel="noopener noreferrer">'+(th?'นโยบายการใช้งานคุกกี้':'Cookie Policy')+'</a>'+
      '<a href="https://www.malee.co.th/policy/data-subject" target="_blank" rel="noopener noreferrer">'+(th?'การใช้สิทธิของเจ้าของข้อมูลส่วนบุคคล':'Data Subject Rights')+'</a>'+
      '<a href="sitemap.html">'+(th?'แผนผังเว็บไซต์':'Sitemap')+'</a>'+
      '<a href="https://www.malee.co.th/sitemap" target="_blank" rel="noopener noreferrer">'+(th?'แผนผังเว็บไซต์ทางการ':'Official sitemap')+'</a>'+
      '</div>';
  }
  function applySiteLang(){
    var th=lang()==='th';
    document.querySelectorAll('[data-en]').forEach(function(n){
      var v=th?n.getAttribute('data-th'):n.getAttribute('data-en');
      if(v!=null) n.innerHTML=v;
    });
    var shop=document.querySelector('#shopbar .lbl');
    if(shop) shop.textContent=th?'ซื้อและติดตาม':'Shop & Follow';
    mountNav(); mountFoot();
  }
  window.MaleeSite={links:LINKS,apply:applySiteLang,lang:lang};
  function boot(){
    mountShop(); mountNav(); mountFoot(); applySiteLang();
    var en=document.getElementById('lEN'), th=document.getElementById('lTH');
    if(en&&!en._site){en._site=1; en.addEventListener('click',function(){localStorage.setItem('mpsLang','en'); document.documentElement.lang='en'; applySiteLang();});}
    if(th&&!th._site){th._site=1; th.addEventListener('click',function(){localStorage.setItem('mpsLang','th'); document.documentElement.lang='th'; applySiteLang();});}
  }
  if(document.readyState==='loading') document.addEventListener('DOMContentLoaded',boot); else boot();
})();
