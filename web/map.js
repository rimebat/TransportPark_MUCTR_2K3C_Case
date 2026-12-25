// Coordinates refer to the 1536 × 1024 illustration. No geographic data is used.
const W=1536,H=1024
const paths={
  'R-01':'M366 470 L470 432 Q552 408 625 416 Q700 416 743 432 L776 451 L855 471 L916 456 Q976 460 1007 462 L1119 444 Q1204 437 1265 456',
  'R-02':'M357 410 Q360 314 402 244 Q408 233 422 237 L519 279 Q529 283 535 273 Q602 174 686 172 Q799 151 837 158 Q951 163 1008 209 Q1018 218 1029 205 L1077 151 Q1085 140 1097 147 Q1177 190 1209 244',
  'R-03':'M898 448 L954 367 Q1020 298 1104 308 L1124 360 Q1128 369 1140 365 L1248 324 Q1292 311 1341 306 L1497 258',
  'R-04':'M367 509 Q353 538 297 594 L231 675 Q213 699 239 714 Q329 768 393 771 Q405 772 408 788 L415 815 Q418 828 433 825 Q513 815 547 749 Q587 678 678 644 Q696 643 699 705 L684 775 Q683 791 698 794 Q798 831 891 807 L1042 735',
  'R-05':'M1251 322 Q1295 454 1220 538 L1163 679 L1129 787 Q1114 869 1086 899 Q1057 935 953 961 L895 971 Q880 974 878 961 L857 871',
  'R-06':'M585 103 Q452 148 406 235 Q351 327 357 395 L365 465 Q370 475 380 470 L465 434 Q514 421 559 418'
}
const colors=['#225bf6','#f6732a','#8054e9','#089f94','#cc477a','#a47c23']
const order=['R-02','R-04','R-05','R-01','R-06','R-03']
export function routeColor(trip,index){
  const n=order.indexOf(trip.route.id)
  return colors[n<0?index%colors.length:n]
}
const labels=[
  [278,304,'Пресня'],[256,558,'Москва-Сити','point'],[542,492,'Арбат'],
  [762,322,'Тверской'],[1115,257,'Красносельский','extra'],[1344,183,'Сокольники','park'],
  [1392,473,'Лефортово'],[1047,397,'Басманный'],[824,609,'Кремль','point'],
  [389,881,'Хамовники'],[790,740,'Якиманка','extra'],[1258,710,'Таганка'],
  [969,876,'Павелецкая','point'],[609,956,'Парк Горького','park'],[145,923,'Лужники','park'],
  [842,92,'Мещанский','extra']
]
export function renderMap(trips,symbol,ic,name,tracks){
  const control=(key,title,icon)=>`<button data-map="${key}" title="${title}" aria-label="${title}">${ic(icon,21)}</button>`
  const lines=trips.map((t,i)=>{
    const d=paths[t.route.id]||paths[order[i%order.length]]
    return `<g style="color:${routeColor(t,i)}">
      <path d="${d}" class="track outline"/><path d="${d}" class="track way"/>
      <g class="chevrons"></g></g>`
  }).join('')
  const pins=trips.map((t,i)=>`<div class="journey" style="--route:${routeColor(t,i)}">
    <i class="stop"></i><i class="stop end"></i>
    <button class="marker" data-trip="${t.id}" aria-label="Рейс ${t.id}, ${name(t)}" title="Открыть рейс ${t.id}">
      <span class="markerIcon">${ic(symbol(t.vehicle),23)}</span><b>${name(t)}</b>
    </button></div>`).join('')
  return `<section id="map" aria-label="Схема движения по Москве">
    <div id="canvas">
      <div id="city">
        <div class="paper"></div>
        <div class="places" aria-hidden="true">${labels.map(([x,y,label,type=''])=>`<span class="${type}" style="left:${x/W*100}%;top:${y/H*100}%">${label}</span>`).join('')}</div>
        <svg id="lines" viewBox="0 0 ${W} ${H}" aria-hidden="true">${lines}</svg>
        ${pins}
      </div>
    </div>
    <div class="finder">
      <div class="findBar">${ic('Search',21)}<input id="find" type="search" autocomplete="off" placeholder="Машина, водитель, рейс" aria-label="Поиск по парку" aria-controls="results"><kbd>${/Mac|iPhone|iPad/.test(navigator.platform)?'⌘ K':'Ctrl K'}</kbd></div>
      <div id="results" hidden></div>
    </div>
    <div class="tools">
      ${control('expand','На весь экран','Maximize2')}
      <div class="zoom">${control('in','Приблизить','Plus')}${control('out','Отдалить','Minus')}</div>
      ${control('fit','Показать весь парк','LocateFixed')}
    </div>
    ${trips.length?'<button class="simulation" data-map="play"></button>':'<div class="mapempty">Нет рейсов в пути</div>'}
    <div class="mapTray">
      <h2>В пути <small>${trips.length}</small></h2>
      ${tracks||'<p class="empty">Сейчас в пути нет машин</p>'}
      <a class="reserve" href="#trips">Журнал рейсов <span>Все рейсы ${ic('ArrowRight',16)}</span></a>
    </div>
  </section>`
}

export function startMap(trips,ic){
  const map=document.querySelector('#map')
  const canvas=map.querySelector('#canvas'),city=map.querySelector('#city')
  const control=k=>map.querySelector(`[data-map="${k}"]`)
  let zoom=1,scale=1,x=0,y=0,w,h,pan,frame,prev=0,elapsed=0
  let paused=matchMedia('(prefers-reduced-motion: reduce)').matches
  const clamp=(n,lo,hi)=>Math.max(lo,Math.min(n,hi))
  const lines=[...map.querySelectorAll('.way')].map((path,i)=>{
    const len=path.getTotalLength(),point=offset=>path.getPointAtLength(offset*len)
    const group=city.querySelectorAll('.journey')[i],marker=group.querySelector('.marker')
    const index=order.indexOf(trips[i].route.id)
    const start=([.42,.34,.44,.55,.73,.61][index]??.22)+i*.017
    const peers=trips.slice(0,i).filter(t=>t.route.id===trips[i].route.id).length
    group.querySelectorAll('.stop').forEach((el,j)=>{
      const p=point(j)
      el.style.left=p.x/W*100+'%';el.style.top=p.y/H*100+'%'
    })
    for(let d=115;d<len-65;d+=180){
      const a=path.getPointAtLength(d),b=path.getPointAtLength(d+2)
      const arrow=document.createElementNS('http://www.w3.org/2000/svg','path')
      arrow.setAttribute('d','M-4 -5 1 0 -4 5')
      arrow.setAttribute('transform',`translate(${a.x} ${a.y}) rotate(${Math.atan2(b.y-a.y,b.x-a.x)*180/Math.PI})`)
      path.nextElementSibling.append(arrow)
    }
    const position=time=>{
      const phase=(start+peers*.27+time/(50000+len*32))%1
      const p=point(phase)
      marker.style.transform=`translate3d(${p.x*scale}px,${p.y*scale}px,0)`
      marker.classList.toggle('flip',x+p.x*scale>w-174)
    }
    const rows=[document.querySelectorAll('#live .running')[i],map.querySelectorAll('.mapTray .running')[i]]
    const highlight=on=>{
      rows.forEach(row=>row.classList.toggle('highlight',on))
      marker.classList.toggle('highlight',on)
    }
    rows.forEach(row=>{
      row.onpointerenter=row.onfocus=()=>highlight(true)
      row.onpointerleave=row.onblur=()=>highlight(false)
    })
    marker.onpointerenter=()=>{marker.classList.add('still');highlight(true)}
    marker.onpointerleave=()=>{marker.classList.remove('still');highlight(false)}
    return {marker,position}
  })
  // Keep the entire loop on screen at the initial zoom, with room for the controls.
  // Mirrored margins extend the artwork on narrow and panoramic displays.
  const captions=[...city.querySelectorAll('.places span')]
  const controls=[...map.querySelectorAll('.findBar,.tools button,.simulation,.mapempty')]
  let base,shift,captionSizes,occupied
  function measure(){
    const rect=map.getBoundingClientRect()
    occupied=controls.map(el=>{
      const r=el.getBoundingClientRect()
      return [r.left-rect.left-6,r.top-rect.top-7,r.right-rect.left+6,r.bottom-rect.top+7]
    })
    captionSizes=captions.map(el=>[el.offsetWidth/2+5,el.offsetHeight/2+3])
  }
  function draw(){
    const prevScale=scale
    scale=zoom*base
    const dx=w-W*scale,dy=h-H*scale
    x=dx>0?dx/2:clamp(x,dx,0)
    y=dy>0?Math.min(dy,dy/2+shift):clamp(y,dy,0)
    city.style.cssText=`width:${scale*W}px;height:${scale*H}px;transform:translate3d(${x}px,${y}px,0)`
    map.classList.toggle('wideMap',dx>0)
    map.classList.toggle('small',w<705)
    map.classList.toggle('close',scale>1.05)
    if(!captionSizes||(prevScale>1.05)!==(scale>1.05))measure()
    captions.forEach((el,i)=>{
      const [a,b]=captionSizes[i],cx=x+labels[i][0]*scale,cy=y+labels[i][1]*scale
      const clipped=cx<a||cx>w-a||cy<b||cy>h-b
      const covered=occupied.some(([l,t,r,d])=>cx+a>l&&cy+b>t&&cx-a<r&&cy-b<d)
      el.style.visibility=clipped||covered?'hidden':''
    })
    control('out').disabled=zoom<=1
    control('in').disabled=zoom>=3
    lines.forEach(l=>l.position(elapsed))
  }
  function fit(){
    w=canvas.clientWidth;h=canvas.clientHeight
    if(!w||!h)return
    zoom=1
    shift=w<580?18:0
    base=Math.max(h/1450,w/2090,Math.min(Math.max(w/W,h/H),w/(w<580?1490:1300),h/(w<580?1170:1024)))
    x=(w-W*base)/2;y=(h-H*base)/2
    captionSizes=null
    draw()
  }
  function magnify(ratio,cx=w/2,cy=h/2){
    const value=clamp(zoom*ratio,1,3)
    x=cx-(cx-x)*value/zoom;y=cy-(cy-y)*value/zoom
    zoom=value;draw()
  }
  control('fit').onclick=fit
  control('in').onclick=()=>magnify(1.35)
  control('out').onclick=()=>magnify(1/1.35)
  control('expand').onclick=e=>{
    const expanded=map.classList.toggle('expanded'),button=e.currentTarget
    button.innerHTML=ic(expanded?'Minimize2':'Maximize2',21)
    button.title=expanded?'Свернуть карту':'На весь экран'
    button.setAttribute('aria-label',button.title)
    fit()
  }
  canvas.onwheel=e=>{
    if(!map.classList.contains('expanded')&&matchMedia('(max-width:800px), (max-aspect-ratio:11/10) and (max-width:1300px)').matches)return
    e.preventDefault()
    const r=map.getBoundingClientRect()
    magnify(Math.exp(-e.deltaY*.002),e.clientX-r.left,e.clientY-r.top)
  }
  canvas.onpointerdown=e=>{
    if(e.button||e.target.closest('button'))return
    pan={x:e.clientX-x,y:e.clientY-y}
    canvas.setPointerCapture(e.pointerId)
  }
  canvas.onpointermove=e=>{
    if(!pan||!canvas.hasPointerCapture(e.pointerId))return
    x=e.clientX-pan.x;y=e.clientY-pan.y;draw()
  }
  canvas.onlostpointercapture=()=>pan=null
  const size=new ResizeObserver(fit)
  size.observe(canvas);fit()
  function tick(t){
    if(prev)elapsed+=Math.min(t-prev,80)
    prev=t
    lines.forEach(l=>{
      if(!l.marker.matches('.still,:focus-visible'))l.position(elapsed)
    })
    frame=requestAnimationFrame(tick)
  }
  function sync(){
    const btn=control('play')
    if(!btn)return
    btn.innerHTML=ic(paused?'Play':'Pause',15)+(paused?'Продолжить':'Симуляция')
    btn.title=paused?'Продолжить движение':'Приостановить движение'
    btn.setAttribute('aria-label',btn.title)
    btn.onclick=()=>{paused=!paused;sync()}
    cancelAnimationFrame(frame)
    prev=0
    if(!paused)frame=requestAnimationFrame(tick)
  }
  sync()
  return ()=>{size.disconnect();cancelAnimationFrame(frame)}
}
