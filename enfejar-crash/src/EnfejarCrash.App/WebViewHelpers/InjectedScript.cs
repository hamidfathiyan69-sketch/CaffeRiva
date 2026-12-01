namespace EnfejarCrash.App.WebViewHelpers;

/// <summary>
/// JS injected into every page the browser loads. It reads the crash game's
/// HISTORY STRIP (the row of past multipliers at the top of the game) and posts
/// each newly-completed round back to the engine via
/// window.chrome.webview.postMessage. The strip literally shows finished rounds
/// as text, so it is the most reliable source.
///
/// How it works:
///   1. Collect every leaf element whose text looks like "2.55x".
///   2. Tally those values per ancestor container; the history strip is the
///      tight container holding the most such values (score = n^2 / size, so a
///      dedicated strip beats a big page container that merely contains it).
///   3. The strip is newest-first; reverse it to chronological order and diff it
///      against what we've already sent (longest prefix/suffix overlap). Post
///      only the new rounds, oldest-to-newest.
///
/// If your site's markup differs, adjust the detection here.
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

  // Find the history strip: the tight container with the most 'Nx' values.
  function getStrip(){
    var leaves=[];
    var els=document.querySelectorAll('body *');
    for(var i=0;i<els.length;i++){
      var el=els[i];
      if(el.children.length!==0) continue;
      var v=valOf(el.textContent);
      if(v!=null) leaves.push({el:el, v:v});
    }
    if(leaves.length<4) return null;
    // tally Nx values per ancestor (up to 5 levels), preserving document order
    var tally={};
    for(var li=0;li<leaves.length;li++){
      var a=leaves[li].el.parentElement, d=0;
      while(a && a!==document.body && d<5){
        (tally[a]=tally[a]||[]).push(leaves[li].v);
        a=a.parentElement; d++;
      }
    }
    var best=null, bestScore=-1;
    for(var a in tally){
      var arr=tally[a];
      if(arr.length<4) continue;
      var size=a.querySelectorAll('*').length || 1;
      var score=(arr.length*arr.length)/size; // dense, dedicated strip wins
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
    // new rounds are the tail of T after the overlap with sent's tail.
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
