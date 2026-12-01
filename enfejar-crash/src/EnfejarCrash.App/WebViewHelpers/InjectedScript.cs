namespace EnfejarCrash.App.WebViewHelpers;

/// <summary>
/// JS injected into every page the browser loads (WebView2 runs it in all frames,
/// including the game iframe). It reads the crash game's HISTORY STRIP (the row of
/// past multipliers at the top of the game) and posts each newly-completed round
/// back to the engine via window.chrome.webview.postMessage.
///
/// Robustness notes:
///   - Values are found by walking TEXT NODES (not leaf elements), so a value is
///     found even when it shares its element with child nodes (icons, etc.).
///   - The strip is the tight container holding the most 'Nx' values (score =
///     n^2 / subtree-size, so a dedicated strip beats a big page container).
///   - The strip is newest-first; it is reversed to chronological order and
///     diffed against what we've already sent (longest prefix/suffix overlap),
///     posting only the new rounds, oldest-to-newest.
/// </summary>
public static class InjectedScript
{
    public const string Script = @"
(function(){
  if(location.protocol==='file:'||location.href.indexOf('about:')===0) return;
  var re=/(\d{1,3}(?:\.\d{1,2})?)\s*[x×]/g;
  var sent=[]; // ordered values already posted (chronological)

  function valOf(text){
    re.lastIndex=0;
    var m=re.exec(text||'');
    if(!m) return null;
    var v=parseFloat(m[1]);
    if(v<0 || v>1000) return null;
    return v<1 ? 1.0 : v; // '0x' = instant crash ~1.0x
  }

  // Collect every 'Nx' value with the element that directly holds its text.
  function collectValues(){
    var out=[];
    var walker=document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT, null);
    var node;
    while((node=walker.nextNode())){
      var v=valOf(node.textContent);
      if(v!=null && node.parentElement) out.push({el:node.parentElement, v:v});
    }
    return out;
  }

  // Find the history strip: the tight container with the most 'Nx' values.
  function getStrip(){
    var leaves=collectValues();
    if(leaves.length<4) return null;
    var tally={};
    for(var i=0;i<leaves.length;i++){
      var a=leaves[i].el, d=0;
      while(a && a!==document.body && d<6){
        (tally[a]=tally[a]||[]).push(leaves[i].v);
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

  function send(v){
    window.chrome.webview.postMessage(JSON.stringify({type:'round', value:v}));
    sent.push(v);
    if(sent.length>300) sent=sent.slice(-300);
  }

  // Strip is newest-first; reverse to chronological, then diff vs `sent`.
  function newRounds(Tdisp){
    var T=Tdisp.slice().reverse(); // chronological (oldest -> newest)
    if(sent.length===0) return T.slice(); // first sighting: backfill all
    var overlap=0, maxO=Math.min(T.length, sent.length);
    for(var len=maxO; len>0; len--){
      var ok=true;
      for(var i=0;i<len;i++) if(T[i]!==sent[sent.length-len+i]){ ok=false; break; }
      if(ok){ overlap=len; break; }
    }
    return T.slice(overlap);
  }

  function scan(){
    var T=getStrip();
    if(!T) return;
    var fresh=newRounds(T);
    for(var i=0;i<fresh.length;i++) send(fresh[i]);
  }
  setInterval(scan,800);
})();";
}
