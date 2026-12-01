namespace EnfejarCrash.App.WebViewHelpers;

/// <summary>
/// JS injected into every page/frame the browser loads (WebView2 runs it in all
/// frames, including the crash-game iframe). It reads finished rounds from the
/// game and posts them to the engine via window.chrome.webview.postMessage.
///
/// Two strategies (history strip preferred, live multiplier as fallback):
///   A. History strip — the row of past multipliers. Found by walking TEXT
///      NODES and tallying 'Nx' values per ancestor container; the tight
///      container with the most values wins. The strip is newest-first, so it
///      is reversed to chronological order and diffed against what we've sent.
///   B. Live multiplier — the big on-screen number (largest font 'Nx'). When
///      it drops sharply a round has ended; its peak is posted.
///
/// The script only acts when it actually finds game data, so on a landing page
/// (no game) it stays idle — it focuses on the game itself.
/// </summary>
public static class InjectedScript
{
    public const string Script = @"
(function(){
  if(location.protocol==='file:'||location.href.indexOf('about:')===0) return;
  var re=/(\d{1,3}(?:\.\d{1,2})?)\s*[x×]/g;
  var sent=[];            // ordered values already posted (chronological)
  var lastLive=0, peak=0; // live-multiplier tracking (fallback)

  function valOf(text){
    re.lastIndex=0;
    var m=re.exec(text||'');
    if(!m) return null;
    var v=parseFloat(m[1]);
    if(v<0 || v>1000) return null;
    return v<1 ? 1.0 : v; // '0x' = instant crash ~1.0x
  }

  // Every 'Nx' value on the page, with the element holding its text + font size.
  function collect(){
    var out=[];
    var walker=document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT, null);
    var node;
    while((node=walker.nextNode())){
      var v=valOf(node.textContent);
      if(v!=null && node.parentElement){
        var fs=parseFloat(getComputedStyle(node.parentElement).fontSize)||0;
        out.push({el:node.parentElement, v:v, fs:fs});
      }
    }
    return out;
  }

  // Strategy A: history strip = tight container with the most 'Nx' values.
  function findStrip(vals){
    if(vals.length<4) return null;
    var tally={};
    for(var i=0;i<vals.length;i++){
      var a=vals[i].el, d=0;
      while(a && a!==document.body && d<6){
        (tally[a]=tally[a]||[]).push(vals[i].v);
        a=a.parentElement; d++;
      }
    }
    var best=null, bestScore=-1;
    for(var a in tally){
      var arr=tally[a];
      if(arr.length<4) continue;
      var size=a.querySelectorAll('*').length || 1;
      var score=(arr.length*arr.length)/size;
      if(score>bestScore){ bestScore=score; best=arr; }
    }
    return best;
  }

  // Strategy B: live multiplier = 'Nx' element with the largest font.
  function findLive(vals){
    var best=null, bestFs=0;
    for(var i=0;i<vals.length;i++) if(vals[i].fs>bestFs){ bestFs=vals[i].fs; best=vals[i].v; }
    return best;
  }

  function send(v){
    window.chrome.webview.postMessage(JSON.stringify({type:'round', value:v}));
    sent.push(v);
    if(sent.length>300) sent=sent.slice(-300);
  }

  // Strip is newest-first; reverse to chronological, then diff vs `sent`.
  function newFromStrip(Tdisp){
    var T=Tdisp.slice().reverse();
    if(sent.length===0) return T.slice();
    var overlap=0, maxO=Math.min(T.length, sent.length);
    for(var len=maxO; len>0; len--){
      var ok=true;
      for(var i=0;i<len;i++) if(T[i]!==sent[sent.length-len+i]){ ok=false; break; }
      if(ok){ overlap=len; break; }
    }
    return T.slice(overlap);
  }

  function scan(){
    var vals=collect();
    if(!vals.length) return; // not a game page -> stay idle
    var strip=findStrip(vals);
    if(strip){
      var fresh=newFromStrip(strip);
      for(var i=0;i<fresh.length;i++) send(fresh[i]);
      return;
    }
    var live=findLive(vals);
    if(live!=null){
      if(live>peak) peak=live;
      if(lastLive && live<lastLive*0.5 && peak>=1){ send(peak); peak=live; }
      lastLive=live;
    }
  }
  setInterval(scan,700);
})();";
}
