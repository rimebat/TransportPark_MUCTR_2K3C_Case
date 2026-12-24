import {renderMap,startMap,routeColor} from './map.js'

const $=s=>document.querySelector(s)
const view=$('#view'), modal=$('#modal')
const sections={
  home:'Обзор',trips:'Рейсы',vehicles:'Транспорт',drivers:'Водители',routes:'Маршруты',report:'Отчёт'
}
const kinds={car:'Легковые',truck:'Грузовые',bus:'Автобусы',ev:'Электромобили'}
const symbols={car:'CarFront',truck:'Truck',bus:'BusFront',ev:'Zap'}
const statuses={in_progress:'В пути',planned:'Запланирован',completed:'Завершён',cancelled:'Отменён'}
const nameOp={vehicles:'Добавить транспорт',drivers:'Добавить водителя',routes:'Добавить маршрут'}
const keyOf={vehicles:'vehicle',drivers:'driver',routes:'route'}
let db,section,filter='all',query='',stopMap,timer,locked=false
const esc=value=>String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;').replaceAll("'",'&#39;')
const ic=(name,size=18)=>`<svg aria-hidden="true" class="icon" width="${size}" height="${size}"><use href="icons.svg#${name}"/></svg>`
const fmt=(n,dec=3)=>n.toLocaleString('ru-RU',{maximumFractionDigits:dec})
const money=k=>(k/100).toLocaleString('ru-RU',{minimumFractionDigits:2,maximumFractionDigits:2})+' ₽'
const vehicle=id=>db.vehicles.find(v=>v.id===id)
const driver=id=>db.drivers.find(v=>v.id===id)
const kind=v=>v.kind==='car'&&v.drive==='electric'?'ev':v.kind
const symbol=id=>symbols[kind(vehicle(id))]
const group=(vs,k)=>vs.filter(v=>kind(v)===k)
const active=t=>['planned','in_progress'].includes(t.status)
const byNumber=(a,b)=>b.id.localeCompare(a.id,'en',{numeric:true})
const routeName=r=>`${esc(r.from)} <span class="arr">→</span> ${esc(r.to)}`
const badge=(code,label=statuses[code])=>`<span class="badge ${code}">${label}</span>`
const availability=v=>v.free?badge('completed','Свободен'):badge('planned','Занят')
const primary=(label,action,icon='Plus')=>`<button class="btn primary" data-act="${action}">${ic(icon,19)}${label}</button>`
const btn=(label,action,icon)=>`<button type="button" class="btn" data-act="${action}">${icon?ic(icon,17):''}${label}</button>`
const newTrip=()=>primary('Новый рейс','plan')
const errorMap={
 'Load exceeds':'Перегруз. Уменьшите число пассажиров или вес груза.',
 'battery capacity':'Для этого рейса недостаточно заряда.',
 'already reserved':'Эта машина или водитель уже заняты.',
 'category does not':'У водителя нет нужной категории.',
 'referenced by trip':'Запись связана с историей рейсов. Удаление невозможно.',
 'Duplicate':'Такой номер уже используется. Обновите страницу.',
 'must be between':'У легковой машины должно быть от 1 до 8 мест.',
 'Invalid':'Проверьте числа и допустимые значения.',
 'overflow':'Число слишком велико. Уменьшите значение.',
 'must be finite':'Проверьте расстояние, вместимость и параметры расхода.'
}
function message(e){return Object.entries(errorMap).find(([key])=>e.message.includes(key))?.[1]||e.message}
async function request(op,args=[]){
  let r
  try{
    r=await fetch('/api',{method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({op,args:args.map(String),revision:db?.revision})})
  }catch{throw Error('Соединение с парком потеряно. Запустите Start.command и обновите страницу.')}
  const data=await r.json()
  if(!r.ok)throw Error(data.error||'Не удалось выполнить команду.')
  return data
}
function notice(text){
  const n=$('#notice')
  n.hidden=false;n.innerHTML=ic('CircleCheck',19)+esc(text)
  clearTimeout(timer);timer=setTimeout(()=>n.hidden=true,3200)
}
function error(text){
  const el=$('#error')
  if(!el)return notice(text)
  el.hidden=false;el.textContent=text;el.scrollIntoView({block:'nearest'})
}
async function update(op,args,text,after){
  if(locked)return
  locked=true;modal.setAttribute('aria-busy','true')
  try{
    db=await request(op,args)
    modal.close()
    if(op==='reset'||op.startsWith('add-')){query='';filter='all'}
    render();notice(text)
    if(after)after()
  }catch(e){error(message(e))}
  finally{locked=false;modal.removeAttribute('aria-busy')}
}
function clock(){
  const now=new Date(),date=now.toLocaleDateString('ru-RU',{day:'numeric',month:'long'})
  $('#clock').innerHTML=`<span>${date}</span><b>${now.toLocaleTimeString('ru-RU',{hour:'2-digit',minute:'2-digit'})}</b>`
}
clock();setInterval(clock,10000)

function title(name,actions,sub=''){
  return `<div class="pagehead"><div><h1>${name}</h1>${sub?`<div class="sub">${sub}</div>`:''}</div><div class="actions">${actions}</div></div>`
}
let boardTab='fleet'
function overview(){
  const running=db.trips.filter(t=>t.status==='in_progress')
  const stats=[
    ['Свободно',db.report.free,'#14b68a','#vehicles/free'],
    ['В пути',running.length,'#2159ed','#trips/in_progress'],
    ['В резерве',db.report.planned,'#ff912e','#trips/planned']
  ]
  const fleet=Object.entries(kinds).map(([k,label])=>{
    const list=group(db.vehicles,k),free=list.filter(v=>v.free).length
    return `<a class="fleetRow" href="#vehicles/${k}">
      <span class="cutout"><span class="photo ${k}"></span></span>
      <span><b>${label}</b><small>${list.length?'Свободно '+free+' из '+list.length:'Нет машин'}</small></span>
      ${ic('ChevronRight',18)}</a>`
  }).join('')
  const tracks=running.map((t,i)=>{
    const v=vehicle(t.vehicle)
    return `<button class="running" data-trip="${t.id}" style="--route:${routeColor(t,i)}">
      <span class="transport">${ic(symbol(v.id),23)}</span>
      <span class="destination"><b>${routeName(t.route)}</b><span>${esc(v.name)} · ${esc(driver(t.driver).name)}</span>
      <span class="tripCode">${t.id} · ${fmt(t.route.km)} км</span></span>${ic('ChevronRight',17)}</button>`
  }).join('')
  view.innerHTML=`<aside class="dock" aria-label="Сводка по парку">
    <div class="summary">
      <a class="dockTitle" href="#vehicles"><h1>Автопарк <span>${db.vehicles.length}</span></h1>${ic('ArrowUpRight',22)}</a>
      <div class="meter" aria-hidden="true">${stats.filter(s=>s[1]).map(([,count,c])=>`<i style="flex:${count};background:${c}"></i>`).join('')}</div>
      <div class="metrics">${stats.map(([name,count,c,href])=>`<a href="${href}" style="--dot:${c}"><strong>${count}</strong><span>${name}</span></a>`).join('')}</div>
    </div>
    <div class="switch" aria-label="Список на обзоре">
      <button data-board="fleet">Транспорт</button>
      <button data-board="live">В пути <b>${running.length}</b></button>
    </div>
    <div class="dockBody" id="fleet">${fleet}</div>
    <div class="dockBody" id="live">${tracks||'<div class="empty">Сейчас в пути нет машин</div>'}
      <a class="reserve" href="#trips/planned">${ic('Clock3',17)}В плане <b>${db.report.planned}</b><span>К рейсам ${ic('ArrowRight',16)}</span></a>
    </div>
    <div class="dockActions">${newTrip()}${btn('Сравнить стоимость','compare','GitCompareArrows')}</div>
  </aside>
  ${renderMap(running,symbol,ic,t=>esc(vehicle(t.vehicle).name),tracks)}`
  const toggle=which=>{
    boardTab=which
    view.querySelectorAll('[data-board]').forEach(b=>{
      const selected=b.dataset.board===which
      b.setAttribute('aria-pressed',String(selected))
      $('#'+b.dataset.board).hidden=!selected
      b.onclick=()=>toggle(b.dataset.board)
    })
  }
  toggle(boardTab)
  setupFinder()
  stopMap=startMap(running,ic)
}

function setupFinder(){
  const input=$('#find'),list=$('#results'),box=$('.finder')
  const entries=[
    ...[...db.trips].sort((a,b)=>Number(active(b))-Number(active(a))||byNumber(a,b)).map(t=>({
      icon:symbol(t.vehicle),title:t.route.from+' → '+t.route.to,
      note:[statuses[t.status],vehicle(t.vehicle).name,driver(t.driver).name].join(' · '),
      extra:[t.driver,t.vehicle,t.route.id].join(' '),id:t.id,page:'trips'
    })),
    ...db.vehicles.map(v=>({icon:symbol(v.id),title:v.name,note:kinds[kind(v)]+' · '+(v.free?'Свободен':'Занят'),id:v.id,page:'vehicles'})),
    ...db.drivers.map(d=>({icon:'UserRound',title:d.name,note:'Водитель · '+d.categories,id:d.id,page:'drivers'})),
    ...db.routes.map(r=>({icon:'Route',title:r.from+' → '+r.to,note:'Маршрут · '+fmt(r.km)+' км',id:r.id,page:'routes'}))
  ]
  const normalize=s=>s.toLowerCase().replace(/ё/g,'е').replace(/[-\s.]/g,'')
  function search(){
    const q=normalize(input.value)
    const matches=entries.filter(item=>normalize([item.id,item.title,item.note,item.extra].join(' ')).includes(q))
    if(q){
      const rank=v=>normalize(v.id)===q?0:normalize(v.title).startsWith(q)?1:2
      matches.sort((a,b)=>rank(a)-rank(b))
    }
    list.innerHTML=matches.slice(0,8).map(item=>`<button data-page="${item.page}" data-result="${esc(item.id)}">
      ${ic(item.icon,20)}<span><b>${esc(item.title)}</b><small>${esc(item.note)}</small></span>
      <span class="code">${esc(item.id)}</span></button>`).join('')||'<div class="miss">Совпадений нет</div>'
    list.hidden=false
  }
  input.oninput=input.onfocus=search
  box.onfocusout=e=>{if(!box.contains(e.relatedTarget))list.hidden=true}
  list.onmousedown=e=>e.preventDefault()
  list.onclick=e=>{
    const result=e.target.closest('button')
    if(!result)return
    const {page,result:id}=result.dataset
    list.hidden=true;input.blur()
    if(page==='trips')tripInfo(id)
    else{
      history.pushState(null,'','#'+page)
      navigate()
      info(id)
    }
  }
  box.onkeydown=e=>{
    const rows=[...list.querySelectorAll('button')]
    if(e.key==='Escape'){e.stopPropagation();list.hidden=true;document.activeElement.blur()}
    if(e.key==='Enter'&&e.target===input){e.preventDefault();rows[0]?.click()}
    if(e.key==='ArrowDown'||e.key==='ArrowUp'){
      e.preventDefault()
      const i=rows.indexOf(e.target)
      if(e.key==='ArrowUp'&&i<=0)input.focus()
      else rows[Math.min(rows.length-1,i+(e.key==='ArrowDown'?1:-1))]?.focus()
    }
  }
}

function table(head,body){
  if(!body)return `<div class="empty">${ic('Search',24)}<b>Нет записей</b>${filter!=='all'||query?btn('Сбросить фильтры','clear'):''}</div>`
  return `<div class="scroll"><table><thead><tr>${head.map(h=>`<th>${h}</th>`).join('')}</tr></thead><tbody>${body}</tbody></table></div>`
}
function tripTable(rows){
  return table(['Рейс','Маршрут','Транспорт','Водитель','Стоимость','Статус',''],rows.map(t=>`<tr data-trip="${t.id}">
    <td class="code">${t.id}</td><td><b>${routeName(t.route)}</b><div class="secondary">${fmt(t.route.km)} км</div></td>
    <td><span class="inline">${ic(symbol(t.vehicle),17)}<span>${esc(vehicle(t.vehicle).name)}</span></span></td><td>${esc(driver(t.driver).name)}</td>
    <td class="num">${money(t.quote.total)}</td><td>${badge(t.status)}</td><td><button class="square" aria-label="Рейс ${t.id}">${ic('ChevronRight',16)}</button></td></tr>`).join(''))
}
function filters(){
  if(section==='trips')return statuses
  if(section==='vehicles')return {...kinds,free:'Свободны'}
  if(section==='drivers')return {free:'Свободны',B:'Категория B',C:'Категория C',D:'Категория D'}
  return {}
}
function registry(){
  const data=db[section],tags={all:'Все',...filters()}
  if(!Object.hasOwn(tags,filter))filter='all'
  view.innerHTML=title(sections[section]+` <sup>${data.length}</sup>`,section==='trips'?newTrip():primary(nameOp[section],'add'))+
    `<section class="panel">
    <div class="toolbar"><div class="tabs">${Object.entries(tags).map(([k,v])=>`<button data-filter="${k}" class="${k===filter?'selected':''}">${v}</button>`).join('')}</div>
    <label class="search">${ic('Search',17)}<input type="search" aria-label="Поиск" placeholder="Поиск" value="${esc(query)}"></label></div>
    <div id="rows"></div></section>`
  $('.search input').oninput=e=>{query=e.target.value;drawRows()}
  drawRows()
}
function drawRows(){
  const q=query.toLowerCase().trim()
  const rows=db[section].filter(item=>{
    if(filter!=='all'){
      if(filter==='free'&&!item.free)return false
      if(section==='trips'&&item.status!==filter)return false
      if(section==='vehicles'&&filter!=='free'&&kind(item)!==filter)return false
      if(section==='drivers'&&filter!=='free'&&!item.categories.includes(filter))return false
    }
    const fields=[item.name,item.id,item.categories,item.from,item.to]
    if(section==='trips')fields.push(item.route.from,item.route.to,driver(item.driver).name,vehicle(item.vehicle).name,item.vehicle,item.driver)
    return fields.join(' ').toLowerCase().includes(q)
  })
  const actions=r=>`<td><div class="rowActions"><button class="square" title="Создать рейс" aria-label="Создать рейс" data-new="${r.id}">${ic('Plus')}</button><button class="square delete" aria-label="Удалить" title="Удалить" data-remove="${r.id}">${ic('Trash2',16)}</button></div></td>`
  let html
  if(section==='trips') html=tripTable(rows.sort(byNumber))
  if(section==='vehicles') html=table(['Транспорт','Тип','Привод','Вместимость','Категория','Статус',''],rows.map(v=>`<tr data-info="${v.id}">
    <td><div class="vehicleName"><span class="cutout"><span class="photo ${kind(v)}"></span></span><div><b>${esc(v.name)}</b><div class="secondary code">${v.id}</div></div></div></td><td><span class="inline">${ic(symbol(v.id))}${kinds[kind(v)]}</span></td>
    <td>${v.drive==='electric'?'Электро':'ДВС'}</td><td>${capacity(v)}</td><td>${v.category}</td><td>${availability(v)}</td>${actions(v)}</tr>`).join(''))
  if(section==='drivers') html=table(['Водитель','Номер','Категории','Статус','Рейс',''],rows.map(d=>{
    const trip=db.trips.find(t=>t.driver===d.id&&active(t))
    return `<tr data-info="${d.id}"><td><span class="initials">${esc(d.name.trim().split(/\s+/).slice(0,2).map(p=>p.charAt(0)).join(''))}</span><b>${esc(d.name)}</b></td><td class="code">${d.id}</td><td>${d.categories.split('').join(' · ')}</td><td>${availability(d)}</td><td>${trip?.id||'—'}</td>${actions(d)}</tr>`}).join(''))
  if(section==='routes') html=table(['Код','Откуда','Куда','Расстояние',''],rows.map(r=>`<tr data-info="${r.id}"><td class="code">${r.id}</td><td><b>${esc(r.from)}</b></td><td><b>${esc(r.to)}</b></td><td>${fmt(r.km)} км</td>${actions(r)}</tr>`).join(''))
  $('#rows').innerHTML=html
  $('#rows').querySelectorAll('tr[data-info]').forEach(row=>{
    row.tabIndex=0
    row.onkeydown=e=>{
      if(e.key==='Enter'&&e.target===row)row.click()
    }
  })
}
function capacity(v){return [v.seats?fmt(v.seats)+' пасс.':'',v.cargo?fmt(v.cargo)+' кг':''].filter(Boolean).join(' · ')}
function totals(trips){
  return trips.reduce((a,t)=>({km:a.km+t.route.km,cost:a.cost+t.quote.total,energy:a.energy+t.quote.energy,service:a.service+t.quote.service}),{km:0,cost:0,energy:0,service:0})
}
function report(){
  const done=db.trips.filter(t=>t.status==='completed'),summary=totals(done)
  const data=Object.entries(kinds).map(([k,label])=>{
    const trips=done.filter(t=>kind(vehicle(t.vehicle))===k)
    return {k,label,count:trips.length,...totals(trips)}
  })
  view.innerHTML=title('Отчёт по парку',btn('Скачать CSV','download','Download'),'В расходы и пробег входят только завершённые рейсы.')+
    `<div class="fleetGrid">${[['Расходы',money(db.report.cost)],['Пробег',fmt(summary.km)+' км'],['Энергия и топливо',money(summary.energy)],['Обслуживание',money(summary.service)]].map(([k,v])=>`<div class="panel stat">${k}<b>${v}</b></div>`).join('')}</div>
    <div class="panel journal"><div class="sectionhead"><h2>Расходы по типам транспорта</h2></div>
      ${table(['Тип','Рейсы','Пробег','Доля расходов','Расходы'],data.map(d=>`<tr><td><span class="inline">${ic(symbols[d.k])}<b>${d.label}</b></span></td><td>${d.count}</td><td>${fmt(d.km)} км</td><td><div class="bar"><i style="width:${100*d.cost/(summary.cost||1)}%"></i></div></td><td class="num">${money(d.cost)}</td></tr>`).join(''))}
    </div><div class="panel journal"><div class="sectionhead"><h2>Состояние рейсов</h2></div>
    <div class="breakdown">${Object.entries(statuses).map(([k,label])=>`<a href="#trips/${k}">${badge(k,label)} <b>${db.report[k]}</b>${ic('ChevronRight',16)}</a>`).join('')}</div></div>
    <section class="panel journal"><div class="sectionhead"><h2>Завершённые рейсы</h2></div>${tripTable(done.sort(byNumber))}</section>`
}
function download(){
  const rows=[['Рейс','Статус','Откуда','Куда','км','Машина','Водитель','Пассажиры','Груз, кг','Расход','Единица','Энергия, ₽','Сервис, ₽','Расчёт, ₽','Учтено, ₽']]
  const rub=n=>(n/100).toFixed(2).replace('.',',')
  db.trips.forEach(t=>rows.push([t.id,statuses[t.status],t.route.from,t.route.to,t.route.km,vehicle(t.vehicle).name,driver(t.driver).name,t.passengers,t.cargo,t.quote.units,t.quote.unit,rub(t.quote.energy),rub(t.quote.service),rub(t.quote.total),rub(t.status==='completed'?t.quote.total:0)]))
  const csv=rows.map(row=>row.map(v=>'"'+String(v).replace(/^[=+@-]/,"'$&").replaceAll('"','""')+'"').join(';')).join('\r\n')
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob(['\ufeff',csv],{type:'text/csv;charset=utf-8'}))
  a.download='Вектор-рейсы.csv';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)
}
function render(){
  stopMap?.();stopMap=null
  view.dataset.page=section
  $('#nav').innerHTML=Object.entries(sections).map(([k,name])=>`<a href="#${k}" ${k===section?'aria-current="page"':''}>${name}</a>`).join('')
  document.title=sections[section]+' · Вектор'
  if(section==='home')overview()
  else if(section==='report')report()
  else registry()
}
function navigate(){
  const [page,tag]=location.hash.slice(1).split('/')
  section=Object.hasOwn(sections,page)?page:'home';filter=tag||'all';query=''
  modal.close();render();window.scrollTo(0,0)
}

function show(title,html,wide=false){
  modal.className=wide?'wide':''
  modal.innerHTML=`<div class="sectionhead"><h2 id="modalHeading">${title}</h2><button class="square" data-act="close" aria-label="Закрыть">${ic('X',20)}</button></div><div class="dialogBody"><div id="error" role="alert" hidden></div>${html}</div>`
  if(!modal.open)modal.showModal()
  modal.scrollTop=0
}
const entry=(label,val)=>`<div class="entry"><span>${label}</span><b>${val}</b></div>`
function receipt(q,km){
  const u=q.unit==='L'?'л':'кВт·ч'
  const math=q.rate?`<details><summary>Как рассчитана стоимость</summary>
    ${entry('Коэффициент нагрузки',fmt(q.factor,6))}
    ${entry('Норма на 100 км',fmt(q.rate)+' '+u)}
    ${q.battery?entry('Доступная батарея',fmt(q.battery)+' кВт·ч'):''}
    <p>${fmt(km)} / 100 × ${fmt(q.rate)} × ${fmt(q.factor,6)} ≈ ${fmt(q.units,5)} ${u}</p>
    <p>${fmt(q.units,5)} ${u} × ${money(q.price)} ≈ ${money(q.energy)}</p>
    <p>${fmt(km)} км × ${money(q.perKm)} ≈ ${money(q.service)}</p>
    <p>${money(q.energy)} + ${money(q.service)} = <b>${money(q.total)}</b></p>
  </details>`:''

  return `<div class="receipt">${entry('Расход',fmt(q.units,5)+(q.unit==='L'?' л':' кВт·ч'))}
    ${entry(q.unit==='L'?'Топливо':'Электроэнергия',money(q.energy))}${entry('Обслуживание',money(q.service))}
    ${entry('Итого',money(q.total))}${math}</div>`
}
function tripInfo(id){
  const t=db.trips.find(t=>t.id===id)
  const actions=t.status==='planned'?btn('Отменить рейс','cancel')+primary('Начать рейс','start','Play'):t.status==='in_progress'?primary('Завершить рейс','complete','Check'):btn('Закрыть','close')
  show('Рейс '+id,`<div id="trip" data-id="${id}">${badge(t.status)}<h3>${routeName(t.route)}</h3>
    ${entry('Дистанция',fmt(t.route.km)+' км') + entry('Транспорт',esc(vehicle(t.vehicle).name)+' · '+t.vehicle) + entry('Водитель',esc(driver(t.driver).name)) + entry('Нагрузка',t.passengers+' пасс. · '+fmt(t.cargo)+' кг')}
    ${receipt(t.quote,t.route.km)}
    <div class="foot">${actions}</div></div>`)
}
function info(id){
  const item=db[section].find(r=>r.id===id)
  const history=db.trips.filter(t=>section==='routes'?t.route.id===id:t[keyOf[section]]===id).sort(byNumber)
  let details=''
  if(section==='vehicles') details=entry('Тип транспорта',kinds[kind(item)])+entry('Привод',item.drive==='electric'?'Электрический':'ДВС')+entry('Вместимость',capacity(item))+entry('Категория',item.category)
  if(section==='drivers') details=entry('Категории',item.categories.split('').join(' · '))
  if(section==='routes') details=entry('Дистанция',fmt(item.km)+' км')
  show(section==='routes'?routeName(item):esc(item.name),`<p>${id} ${section!=='routes'?availability(item):''}</p>${details}
    <h3>История рейсов</h3>${history.map(t=>`<button class="history" data-trip="${t.id}">${t.id} ${badge(t.status)} ${money(t.quote.total)} ${ic('ChevronRight',16)}</button>`).join('')||'<p>Рейсов пока нет.</p>'}
    <div class="foot"><button class="btn danger" data-remove="${id}">Удалить</button><button class="btn primary" data-new="${id}">Новый рейс</button></div>`)
}
function nextId(prefix,list){
  const n=Math.max(0,...list.filter(i=>i.id.startsWith(prefix+'-')).map(i=>Number(i.id.split('-')[1])))+1
  return prefix+'-'+String(n).padStart(2,'0')
}
const field=(name,label,value='',attrs='')=>`<label>${label}<input required name="${name}" value="${esc(value)}" maxlength="64" ${attrs}></label>`
const number=(name,label,value,min=0,max=100000,step='0.01')=>field(name,label,value,`type="number" step="${step}" min="${min}" max="${max}"`)
const option=(id,label,pick,disabled=false)=>`<option value="${id}" ${id===pick?'selected':''} ${disabled?'disabled':''}>${esc(label)}</option>`
const select=(name,label,options)=>`<label>${label}<select name="${name}" required>${options}</select></label>`
const submit=label=>`<div class="foot">${btn('Закрыть','close')}<button class="btn primary" type="submit">${label}</button></div>`
function add(){
  let fields=''
  if(section==='drivers')fields=field('name','Имя и фамилия','','placeholder="Ирина Лебедева"')+
    `<fieldset><legend>Категории</legend>${['B','C','D'].map(c=>`<label class="check"><input type="checkbox" name="category" value="${c}" ${c==='B'?'checked':''}> ${c}</label>`).join('')}</fieldset>`
  if(section==='routes')fields=field('from','Откуда')+field('to','Куда')+number('km','Расстояние, км',12,.01)
  if(section==='vehicles')fields=field('name','Модель','','placeholder="ГАЗель Next"')+`<div class="pair">${select('kind','Тип','<option value="car">Легковой</option><option value="truck">Грузовой</option><option value="bus">Автобус</option>')}${select('drive','Привод','<option value="combustion">ДВС</option><option value="electric">Электро</option>')}</div><div id="parameters"></div>`
  show(nameOp[section],`<form id="add">${fields}${submit('Добавить')}</form>`)
  const form=$('#add')
  if(section==='vehicles'){
    const type=form.elements.kind,drive=form.elements.drive
    const params=()=>{
      const k=type.value,ev=drive.value==='electric'
      const [rate,service]=({car:[ev?17:8,10],truck:[ev?70:22,25],bus:[ev?95:32,30]})[k]
      $('#parameters').innerHTML=`<div class="pair">${k!=='truck'?number('seats','Места без водителя',k==='car'?4:40,1,k==='car'?8:300,1):''}
        ${k!=='bus'?number('kg','Грузоподъёмность, кг',k==='car'?100:5000,.01):''}</div>
        <div class="pair">${number('rate','Расход, '+(ev?'кВт·ч':'л')+' / 100 км',rate,.01,10000)}
        ${number('price','Цена, ₽ / '+(ev?'кВт·ч':'л'),ev?9:65,0,10000)}</div>
        <div class="pair">${number('service','Обслуживание, ₽ / км',service,0,10000)}
        ${ev?number('battery','Батарея, кВт·ч',k==='car'?60:240,.01):''}</div>`
    }
    type.onchange=drive.onchange=params
    if(filter==='ev')drive.value='electric'
    if(['truck','bus'].includes(filter))type.value=filter
    params()
  }
  form.onsubmit=e=>{
    e.preventDefault()
    const fd=new FormData(form),f=Object.fromEntries(fd)
    if(section==='routes')return update('add-route',[nextId('R',[...db.routes,...db.trips.map(t=>t.route),{id:'R-06'}]),f.from,f.to,f.km],'Маршрут добавлен')
    if(section==='drivers'){
      const cats=fd.getAll('category').join('')
      if(!cats)return error('Укажите хотя бы одну категорию.')
      return update('add-driver',[nextId('D',db.drivers),f.name,cats],'Водитель добавлен')
    }
    const prefix=f.kind==='car'?(f.drive==='electric'?'EV':'CAR'):f.kind==='bus'?'BUS':'TRK'
    const args=[nextId(prefix,db.vehicles),f.name,f.drive,f.rate,Math.round(f.price*100),Math.round(f.service*100)]
    if(f.seats)args.push(f.seats)
    if(f.kg)args.push(f.kg)
    if(f.battery)args.push(f.battery)
    update('add-'+f.kind,args,'Машина добавлена')
  }
}
function confirmRemove(id){
  const item=db[section].find(r=>r.id===id)
  show('Удалить запись?',`<h3>${item.name?esc(item.name):routeName(item)}</h3>
    <p>${section==='routes'?'Созданные рейсы сохранят копию маршрута.':'Удаление доступно только для записей без истории рейсов.'}</p>
    <div class="foot">${btn('Оставить','close')}<button class="btn danger" id="remove">Удалить</button></div>`)
  $('#remove').onclick=()=>update('remove-'+keyOf[section],[id],'Запись удалена')
}

function planner(comparing=false,selection={}){
  if(!db.routes.length||!db.vehicles.length||!db.drivers.length){
    const missing=[['routes','Добавьте маршрут'],['vehicles','Добавьте машину'],['drivers','Добавьте водителя']].find(([k])=>!db[k].length)
    return show('Новый рейс',`<p>${missing[1]}, чтобы создать рейс.</p><div class="foot"><a class="btn primary" href="#${missing[0]}" data-act="close">Открыть реестр</a></div>`)
  }
  const picked=vehicle(selection.vehicle)||db.vehicles.find(v=>v.id==='EV-02'&&v.free)||db.vehicles.find(v=>v.free)||db.vehicles[0]
  const rid=selection.route||db.routes[0].id
  const p=selection.passengers??(picked.kind==='truck'?0:2),kg=selection.cargo??(picked.kind==='bus'?0:picked.kind==='truck'?500:20)
  const routes=db.routes.map(r=>option(r.id,`${r.from} → ${r.to} · ${fmt(r.km)} км`,rid)).join('')
  const vehicles=db.vehicles.map(v=>option(v.id,`${v.name} · ${v.id}${v.free?'':' (занят)'}`,picked.id)).join('')
  show(comparing?'Сравнить стоимость':'Новый рейс',`<form id="plan">
    ${select('route','Маршрут',routes)}
    <div class="pair">${number('passengers','Пассажиры',p,0,500,1)}${number('cargo','Груз, кг',kg)}</div>
    ${comparing?'':select('vehicle','Транспорт',vehicles)+'<p id="limits" class="hint"></p>'+select('driver','Водитель','')}
    <div id="preview" aria-live="polite"></div>
    ${comparing?'':`<div class="foot">${btn('Сравнить','compareForm','GitCompareArrows')}<button type="submit" class="btn primary" disabled>Запланировать</button></div>`}
    </form>`,comparing)
  const form=$('#plan'),f=form.elements,preview=$('#preview'),save=form.querySelector('button[type=submit]')
  const options=()=>Object.fromEntries(new FormData(form))
  const fail=(v,code)=>{
    if(!v.free)return 'Занят в другом рейсе'
    if(code==='battery')return 'Не хватит заряда для этого маршрута'
    if(code==='capacity'&&v.seats===0&&Number(f.passengers.value))return 'Грузовик не перевозит пассажиров'
    if(code==='capacity'&&v.cargo===0&&Number(f.cargo.value))return 'Автобус не перевозит отдельный груз'
    if(code==='capacity')return `Перегруз. Допустимо ${capacity(v)}`
    if(code)return 'Слишком большое значение'
    return ''
  }
  function drivers(){
    const v=vehicle(f.vehicle.value)
    const preferred=f.driver.value||selection.driver||'D-02'
    const list=db.drivers.map(d=>{
      const reason=!d.free?'занят':!d.categories.includes(v.category)?'нет категории '+v.category:''
      return {id:d.id,name:d.name+' · '+d.categories+(reason?' ('+reason+')':''),reason}
    })
    const selected=list.find(d=>!d.reason&&d.id===preferred)||list.find(d=>!d.reason)
    f.driver.innerHTML=(selected?'':'<option value="">Нет свободных водителей этой категории</option>')+list.map(d=>option(d.id,d.name,selected?.id,!!d.reason)).join('')
    $('#limits').textContent=`${capacity(v)} · Категория ${v.category} · ${v.drive==='electric'?'Электропривод':'ДВС'}`
  }
  let ticket=0
  async function refresh(){
    const serial=++ticket
    if(save)save.disabled=true
    const choice=options()
    if(!f.passengers.validity.valid||!f.cargo.validity.valid){
      preview.innerHTML='<p class="warning">Проверьте нагрузку. Число пассажиров должно быть целым, груз — от 0 до 100 000 кг.</p>';return
    }
    try{
      const {prices}=await request('compare',[choice.route,choice.passengers,choice.cargo])
      if(ticket!==serial||!form.isConnected)return
      if(comparing){
        const entries=prices.map(p=>({...p,v:vehicle(p.id),reason:fail(vehicle(p.id),p.error)}))
          .sort((a,b)=>Number(!!a.reason)-Number(!!b.reason)||(a.quote?.total??Infinity)-(b.quote?.total??Infinity))
        preview.innerHTML=`<p class="hint">Сначала доступные машины, от меньшей стоимости к большей. Выберите строку для оформления рейса.</p>`+
          entries.map(r=>`<button type="button" class="comparison" data-pick="${r.id}" ${r.reason?'disabled':''}>${ic(symbol(r.id))}
          <span><b>${esc(r.v.name)}</b><span>${r.reason||(fmt(r.quote.units,4)+(r.quote.unit==='L'?' л':' кВт·ч'))}</span></span>
          <b>${r.quote?money(r.quote.total):'—'}</b>${ic('ChevronRight',16)}</button>`).join('')
      }else{
        const r=prices.find(p=>p.id===choice.vehicle)
        const reason=fail(vehicle(r.id),r.error)||(!f.driver.value?'Добавьте свободного водителя с подходящей категорией.':'')
        preview.innerHTML=(reason?`<div class="warning">${ic('CircleAlert')}${reason}</div>`:'')+(r.quote?receipt(r.quote,db.routes.find(route=>route.id===choice.route).km):'')
        save.disabled=!!reason
      }
    }catch(e){if(serial===ticket&&form.isConnected)preview.innerHTML=`<p class="warning">${esc(message(e))}</p>`}
  }
  if(!comparing)drivers()
  form.oninput=e=>{
    if(e.target.name==='vehicle')drivers()
    refresh()
  }
  form.onclick=e=>{
    const pick=e.target.closest('[data-pick]')
    if(pick)planner(false,{...options(),vehicle:pick.dataset.pick})
    if(e.target.closest('[data-act="compareForm"]'))planner(true,options())
  }
  form.onsubmit=e=>{
    e.preventDefault()
    if(!save||save.disabled)return
    const id=nextId('T',db.trips)
    update('plan',[id,f.vehicle.value,f.driver.value,f.route.value,f.passengers.value,f.cargo.value],'Рейс запланирован',()=>tripInfo(id))
  }
  refresh()
}
function help(){
  show('Управление сменой',`<h3>Как оформить рейс</h3>
  <p>Выберите «Новый рейс», задайте маршрут и нагрузку. Водители подбираются по категории и доступности. Кнопка «Сравнить» покажет расчёт для всего парка.</p>
  <p>После планирования откройте рейс, нажмите «Начать рейс», затем «Завершить рейс». Отмена доступна до старта.</p>
  <h3>Схема движения</h3><p>Нажмите на машину, чтобы открыть рейс. Для поиска по всему парку нажмите ⌘K или Ctrl+K. Схему можно передвигать и масштабировать.</p><p>Маркеры перемещаются по условным траекториям. Скорость анимации не влияет на статус и расход. Только диспетчер завершает рейс.</p>
  <h3>Локальные данные</h3><p>Изменения сохраняются на этом компьютере. Возврат к демо восстановит исходные 12 машин, 9 водителей и 6 маршрутов.</p><div class="foot">${btn('Вернуть демосмену','reset','RotateCcw')}${btn('Закрыть','close')}</div>`)
}
function handle(e){
  const target=e.target.closest('button,[data-trip],[data-info],a[data-act]')
  if(!target||target.disabled||locked)return
  const d=target.dataset,trip=target.closest('[data-trip]')?.dataset.trip
  if(d.new)return planner(false,{[keyOf[section]]:d.new})
  if(d.remove)return confirmRemove(d.remove)
  if(d.info)return info(d.info)
  if(trip)return tripInfo(trip)
  if(d.filter){filter=d.filter;history.replaceState(null,'','#'+section+'/'+filter);render();return}
  switch(d.act){
    case 'close':modal.close();break
    case 'plan':planner();break
    case 'compare':planner(true);break
    case 'clear':location.hash=section;query='';filter='all';render();break
    case 'add':add();break
    case 'download':download();break
    case 'start':case 'complete':case 'cancel':{
      const id=$('#trip').dataset.id
      if(d.act==='cancel'){
        show('Отменить рейс '+id+'?',`<p>Машина и водитель освободятся. Запись об отмене останется в журнале.</p><div class="foot">${btn('Назад','back')}<button class="btn danger" id="cancel">Отменить рейс</button></div>`)
        $('[data-act="back"]').onclick=()=>tripInfo(id)
        $('#cancel').onclick=()=>update('cancel',[id],'Рейс отменён')
      }else update(d.act,[id],d.act==='start'?'Рейс начат':'Рейс завершён. Расходы учтены в отчёте.',d.act==='start'?()=>tripInfo(id):null)
      break
    }
    case 'reset':
      show('Восстановить демосмену?',`<p>Ваши изменения в текущей смене будут удалены. Эта операция необратима.</p><div class="foot">${btn('Назад','help')}${primary('Восстановить','restore','RotateCcw')}</div>`);break
    case 'restore':update('reset',[],'Исходная смена восстановлена',()=>{location.hash='home'});break
    case 'help':help();break
  }
}
document.addEventListener('click',handle)
modal.addEventListener('click',e=>{
  if(e.target!==modal||locked)return
  const r=modal.getBoundingClientRect()
  if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)modal.close()
})
document.addEventListener('keydown',e=>{
  if(section==='home'&&!modal.open&&(e.metaKey||e.ctrlKey)&&e.code==='KeyK'){
    e.preventDefault();$('#find').focus();$('#find').select()
  }
  if(e.key==='Escape'&&!modal.open)$('#map.expanded [data-map="expand"]')?.click()
})
$('#help').onclick=help
async function init(){
  try{
    db=await request('state')
    navigate()
    window.addEventListener('hashchange',navigate)
  }catch(e){
    view.innerHTML=`<div class="empty">${esc(message(e))}<button class="btn" id="retry">Повторить</button></div>`
    $('#retry').onclick=init
  }
}
init()
