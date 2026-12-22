/* Content-page language toggle. Showcase pages keep their own applyLang. */
(function(){
  var lang=localStorage.getItem('mpsLang')||'en';
  var qs=new URLSearchParams(location.search);
  if(qs.get('lang')) lang=qs.get('lang')==='th'?'th':'en';
  function apply(){
    document.documentElement.lang=lang;
    localStorage.setItem('mpsLang',lang);
    var en=document.getElementById('lEN'), th=document.getElementById('lTH');
    if(en) en.classList.toggle('on',lang==='en');
    if(th) th.classList.toggle('on',lang==='th');
    document.querySelectorAll('[data-en]').forEach(function(n){
      var v=lang==='th'?n.getAttribute('data-th'):n.getAttribute('data-en');
      if(v!=null) n.innerHTML=v;
    });
    if(window.MaleeSite) MaleeSite.apply();
    var t=document.body.getAttribute(lang==='th'?'data-title-th':'data-title-en');
    if(t) document.title=t;
  }
  function boot(){
    var en=document.getElementById('lEN'), th=document.getElementById('lTH');
    if(en) en.onclick=function(){lang='en';apply()};
    if(th) th.onclick=function(){lang='th';apply()};
    apply();
  }
  if(document.readyState==='loading') document.addEventListener('DOMContentLoaded',boot); else boot();
})();
