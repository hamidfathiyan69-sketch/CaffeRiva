namespace EnfejarCrash.App.WebViewHelpers;

/// <summary>
/// JS injected into every page the browser loads. Heuristic multiplier scraper:
/// it watches the DOM for "2.55x" style text and, when the live multiplier drops
/// sharply (a round ends), posts the peak back to the engine via
/// window.chrome.webview.postMessage. Best-effort — if your site's layout differs,
/// tweak the regex / round-end heuristic here (same idea as the original Debug dump).
/// </summary>
public static class InjectedScript
{
    public const string Script = @"
(function(){
  if(location.protocol==='file:'||location.href.indexOf('about:')===0) return;
  var last=0;
  var re=/(\d{1,3}(?:\.\d{1,2})?)\s*[x×]/g;
  function scan(){
    var found=[];
    var els=document.querySelectorAll('body *');
    for(var i=0;i<els.length;i++){
      var el=els[i];
      if(el.children.length===0){
        var t=(el.textContent||'').trim();
        var m; re.lastIndex=0;
        while((m=re.exec(t))){ var v=parseFloat(m[1]); if(v>=1&&v<=1000) found.push(v); }
      }
    }
    if(found.length){
      var cur=Math.max.apply(null,found);
      if(last && cur < last*0.5) window.chrome.webview.postMessage(JSON.stringify({type:'round', value:last}));
      last=cur;
    }
  }
  setInterval(scan,700);
})();";
}
