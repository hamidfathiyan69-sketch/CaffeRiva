namespace EnfejarCrash.App.WebViewHelpers;

/// <summary>
/// JS injected into every page the browser loads. It reads the crash game's
/// HISTORY STRIP (the row of past multipliers at the top of the game) and posts
/// each newly-completed round back to the engine via
/// window.chrome.webview.postMessage. The strip is the most reliable source:
/// it literally shows finished rounds as text.
///
/// Strategy:
///   1. Collect every leaf element whose text looks like "2.55x".
///   2. Group them by container; the history strip is the container holding the
///      most such values (>= 4). Its values, in display order, are the recent
///      results (newest first on this site).
///   3. Diff the strip against what we've already sent and post only the new
///      rounds, oldest-to-newest, so the engine's history stays chronological.
///
/// If your site's markup differs, adjust the grouping / order assumptions here.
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
    return (v>=1 && v<=1000) ? v : null;
  }

  // Find the history strip: the container with the most 'Nx' leaf values.
  function getStrip(){
    var els=document.querySelectorAll('body *');
    var byParent={};
    for(var i=0;i<els.length;i++){
      var el=els[i];
      if(el.children.length!==0) continue;
      var v=valOf(el.textContent);
      if(v==null) continue;
      var p=el.parentElement;
      if(!p) continue;
      if(!byParent[p]) byParent[p]=[];
      byParent[p].push(v);
    }
    var best=null,bestLen=0;
    for(var k in byParent){
      if(byParent[k].length>bestLen){ bestLen=byParent[k].length; best=byParent[k]; }
    }
    if(best && bestLen>=4) return best;
    // fallback: try grandparent grouping (values nested one level deeper)
    var byGP={};
    for(var i=0;i<els.length;i++){
      var el=els[i];
      if(el.children.length!==0) continue;
      var v=valOf(el.textContent);
      if(v==null) continue;
      var gp=el.parentElement && el.parentElement.parentElement;
      if(!gp) continue;
      if(!byGP[gp]) byGP[gp]=[];
      byGP[gp].push(v);
    }
    best=null;bestLen=0;
    for(var k2 in byGP){
      if(byGP[k2].length>bestLen){ bestLen=byGP[k2].length; best=byGP[k2]; }
    }
    return (best && bestLen>=4) ? best : null;
  }

  function isTailOf(arr, sub){
    if(sub.length>arr.length) return false;
    var off=arr.length-sub.length;
    for(var i=0;i<sub.length;i++) if(arr[off+i]!==sub[i]) return false;
    return true;
  }

  function send(v){
    window.chrome.webview.postMessage(JSON.stringify({type:'round', value:v}));
    sent.push(v);
    if(sent.length>300) sent=sent.slice(-300);
  }

  // Strip is newest-first (leftmost = most recent). Chronological = reversed.
  function newRounds(T){
    if(sent.length===0){
      // first sighting: backfill the whole strip, oldest -> newest
      var out=[];
      for(var i=T.length-1;i>=0;i--) out.push(T[i]);
      return out;
    }
    // new rounds are prepended (newest-first). Find k so T.slice(k) is the
    // already-known tail of `sent`; T.slice(0,k) are the new rounds.
    for(var k=0;k<=T.length;k++){
      var rest=T.slice(k);
      if(rest.length===0 || isTailOf(sent,rest)){
        var nv=T.slice(0,k); // newest-first
        var res=[];
        for(var j=nv.length-1;j>=0;j--) res.push(nv[j]); // -> chronological
        return res;
      }
    }
    return []; // strip changed unexpectedly; skip this tick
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
