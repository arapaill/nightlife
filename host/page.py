#!/usr/bin/env python3
"""page.py <hunt log>...: write nightlife.html, a replay of the best verified record."""
import re
import sys

best, soups = (0,), 0
for name in sys.argv[1:]:
    log = open(name).read()
    for m in re.finditer(r"total=(\d+) period=(\d+) verified .* b=([0-9a-f]{26})", log):
        best = max(best, (int(m[1]), int(m[2]), m[3]))
    soups += int(open(name + ".hist").readline().split()[1])
if len(best) < 3:
    sys.exit("no verified record in these logs")
n, p, b = best
open('nightlife.html','w').write('''<!DOCTYPE html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Nightlife</title>
<style>body{background:#0b0e14;color:#cfd6e4;font:16px system-ui;display:grid;place-items:center;min-height:100vh;margin:0}main{width:min(92vw,720px)}canvas{width:100%%;border-radius:12px;background:#05070b}h1{font-weight:600;margin:0 0 4px}p{line-height:1.5}button,input{font:inherit}</style>
<main><h1>%d generations</h1><p>The longest-lived Game of Life start found on a 13&times;8 wrap-around grid, out of %s billion random ones. It ends in a cycle of %d.</p>
<canvas id="c" width="1040" height="640" role="img" aria-label="Replay of the pattern"></canvas><p>Generation <b id="g">0</b> <button id="r">Restart</button> <label>Speed <input id="s" type="range" min="1" max="60" value="10"></label></p></main>
<script>const W=13,H=8,N=%d,S="%s",x=c.getContext("2d");let b,a,n;function init(){b=[];a=Array(104).fill(0);n=0;for(let i=0;i<104;i++)b[i]=parseInt(S.substr((i%%W)*2,2),16)>>Math.floor(i/W)&1}
function step(){b=b.map((v,i)=>{let k=0,X=i%%W,Y=Math.floor(i/W);for(let d=-1;d<2;d++)for(let e=-1;e<2;e++)if(d||e)k+=b[(Y+e+H)%%H*W+(X+d+W)%%W];return+(k==3||k==2&&v)});n++}
function draw(){x.clearRect(0,0,1040,640);b.forEach((v,i)=>{a[i]=v?1:a[i]*.6;x.fillStyle=`rgba(90,170,255,${.07+.93*a[i]})`;x.beginPath();x.arc(i%%W*80+40,Math.floor(i/W)*80+40,30,0,7);x.fill()});g.textContent=n<N?n:n+" (in its final cycle)"}
r.onclick=init;init();(function t(){draw();step();if(n>N+60)init();setTimeout(t,1000/s.value)})()</script></html>'''%(n,'%.1f'%(soups/1e9),p,n,b))
print(f"{n} generations, period {p}, {soups} soups, {b}")
