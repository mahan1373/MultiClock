// Append to a temporary copy of panel.html. No network or board required.
(async()=>{
 const check=(v,m)=>{if(!v)throw Error(m)}
 const event={preventDefault(){}}
 let sent, upload, alarmState='idle'
 let networks=[{name:'Guest',signal:-79,secured:false},{name:'Home <WiFi>',signal:-48,secured:true}]
 window.confirm=()=>true
 window.fetch=async (url,options)=>{
   if(url==='/time'){
    check(options.headers['X-Clock-Key']==='0123'&&options.headers['X-Clock-Time'].length===10,'phone time')
    return {ok:true,text:async()=>'timeSet'}
   }
   if(url==='/networks'){
    check(options.headers['X-Clock-Key']==='0123','scan auth')
    return options.method==='POST'?{status:202}:{ok:true,json:async()=>networks}
   }
   if(url.startsWith('/alarm')){
    check(options.headers['X-Clock-Key']==='0123','alarm auth')
    if(url==='/alarm/snooze')alarmState='snoozed'
    if(url==='/alarm/stop')alarmState='idle'
    return {ok:true,text:async()=>alarmState,headers:{get:()=>alarmState==='snoozed'?'295':'0'}}
   }
   check(url==='/config'&&options.headers['X-Clock-Key']==='0123','authentication')
   if(options.body) sent=JSON.parse(options.body)
   return {ok:true,json:async()=>({alarms:[{minute:495,days:65,enabled:false}],citiesEn:['Tehran','Mashhad','London','Dubai','Berlin'],cities:['تهران','مشهد','لندن','دبی','برلین'],world:[1,2,3,4],city:0,theme:0,interval:10,pages:[0,1,2,3,4,5,6]}),text:async()=>'saved'}
 }
 const switchTo=code=>{$('language').value=code;$('language').onchange()}
 switchTo('en')
 check(document.documentElement.dir==='ltr'&&document.title==='Clock settings','English login')
 check(localStorage.getItem('clock.language')==='en','remember language')
 $('pin').value='0123'
 check($('pin').checkValidity() && $('pin').maxLength===4,'4 digits with leading zero')
 for(const wrong of ['123','12345','012345678901','abc1']){
  $('pin').value=wrong
  check(!$('pin').checkValidity(),'invalid PIN length or format')
 }
 $('pin').value='0123'
 await $('login').onsubmit(event)
 check(!$('app').hidden && $('pages').children.length===10,'login')
 check($('settings').elements.lcdTheme.value==='0','auto theme loaded')
 document.querySelector('#theme input[value="1"]').click()
 await $('settings').onsubmit(event)
 check(sent.theme===1 && sent.dimMode===0,'day theme independent of dimming')
 sent=null
 check($('dimTimes').hidden && $('dimMode').selectedIndex===0,'default lighting')
 $('dimMode').selectedIndex=2
 $('dimMode').onchange()
 check(!$('dimTimes').hidden && $('dimStart').value==='22:00' && $('dimEnd').value==='07:00','night schedule')
 $('dimEnd').value='22:00'
 await $('settings').onsubmit(event)
 check(!sent && $('msg').textContent.includes('different'),'same time rejected')
 $('dimEnd').value='07:15'
 check($('sleepTimes').hidden && $('dayLevel').value==='100','legacy lighting')
 $('sleepEnabled').click()
 check(!$('sleepTimes').hidden && $('sleepStart').value==='23:00','sleep controls')
 $('dayLevel').value='77'
 $('nightLevel').value='9'
 $('sleepEnd').value='06:30'
 $('pages').querySelector('input[value="9"]').checked=true
 window.Image=function(){return document.createElement('span')}
 $('chooseMap').open=true
 renderMap()
 const rect=$('tiles').getBoundingClientRect()
 $('placeName').value='Previous city'
 $('tiles').onclick({clientX:rect.left+rect.width/2+40,clientY:rect.top+rect.height/2})
 check(+$('lon').value>51.39,'map selection')
 check(!$('placeName').value,'clear previous city')
 $('chooseMap').open=false
 $('lat').value='-33.5'
 $('lon').value='151.25'
 $('placeName').value='Sydney'
 $('pages').querySelector('input[value="8"]').checked=true
 $('pages').querySelector('input[value="7"]').checked=true
 check(document.documentElement.scrollWidth<=innerWidth,'mobile width')
 check($('city').selectedOptions[0].text==='Tehran'&&$('pages').textContent.includes('Digital clock'),'English names')
 check(!/[\u0600-\u06ff]/.test($('app').innerText),'English settings')
 check(readAlarms()[0].minute===495&&!readAlarms()[0].enabled,'load alarm')
 $('addAlarm').click()
 const alarm=$('alarms').lastElementChild
 alarm.querySelector('input').value='13:45'
 alarm.querySelector('.days button').click()
 check(readAlarms()[1].days===63,'remove Saturday')
 check(document.documentElement.scrollWidth<=innerWidth,'alarm width')
 alarmState='ringing'
 await checkAlarm()
 check(!$('alarmNow').hidden&&!$('snooze').hidden,'alarm controls')
 await checkAlarm('/snooze');await checkAlarm()
 check($('snooze').hidden&&state==='snoozed','snooze')
 check($('countdown').textContent==='04:55','countdown')
 await checkAlarm('/stop');await checkAlarm()
 check($('alarmNow').hidden,'stop')
 clearTimeout(pollTimer)
 $('timeRecovery').hidden=false
 await $('phoneTime').onclick()
 check($('timeRecovery').hidden,'phone time accepted')
 $('dnsMode').value='manual';$('dnsMode').onchange()
 $('dns1').value='256.0.0.1'
 await $('settings').onsubmit(event)
 check(!sent&&$('msg').textContent===text('badDns'),'reject invalid DNS')
 $('dns1').value='1.1.1.1'
 await $('settings').onsubmit(event)
 check(sent.dns.join(',')==='1.1.1.1,','manual DNS')
 $('dnsMode').value='auto';$('dnsMode').onchange()
 await $('settings').onsubmit(event)
 check(sent.dns.join(',')===',','restore DHCP')
 await scanWifi()
 const select=$('networks')
 check(select.options[1].text.includes('Home <WiFi>'),'sort networks')
 select.value='0';select.onchange()
 check($('pass').required&&!$('networkKey').hidden,'secured')
 $('pass').value='test1234'
 switchTo('fa')
 check(select.value==='0'&&$('pass').value==='test1234','retain selection')
 await $('settings').onsubmit(event)
 check(sent.ssid==='Home <WiFi>'&&sent.pass==='test1234','wifi save')
 select.value='1';select.onchange()
 check(!$('pass').required&&$('networkKey').hidden,'open network')
 select.value='manual';select.onchange()
 check(!$('manualName').hidden&&$('ssid').required,'hidden network')
 select.value='';select.onchange()
 networks=[]
 await scanWifi()
 check(select.options.length===2&&scanStatus==='noNetworks','empty scan')
 switchTo('en')
 const fields=Array.from(document.querySelectorAll('#pages .seconds'))
 check(fields.length===10&&fields.every(f=>f.value==='10'),'legacy duration')
 $('interval').value='15'
 $('applyTime').click()
 check(fields.every(f=>f.value==='15'),'apply all')
 fields[0].value='3'
 fields[1].value='300'
 fields[2].value='42'
 fields[9].value='301'
 check(!fields[9].checkValidity(),'duration range')
 fields[9].value='27'
 $('pages').children[0].querySelectorAll('button')[1].click()
 $('pages').children[2].querySelector('input').checked=false
 $('interval').value='15'
 document.querySelector('#theme input[value="2"]').click()
 $('city').value='2'
 switchTo('fa')
 check(document.documentElement.dir==='rtl'&&$('city').selectedOptions[0].text==='لندن','Persian city')
 check($('pages').textContent.includes('ساعت عقربه‌ای')&&$('settings').elements.lcdTheme.value==='2','Persian settings')
 check(document.documentElement.scrollWidth<=innerWidth,'Persian width')
 switchTo('en')
 check($('city').value==='2'&&$('interval').value==='15','preserve edits')
 await $('settings').onsubmit(event)
 check(sent.alarms.length===2&&sent.alarms[1].minute===825&&sent.alarms[1].days===63&&sent.alarms[1].enabled,'alarm save')
 alarm.querySelector('.alarmTop button').click()
 check(readAlarms().length===1,'delete alarm')
 for(const b of $('alarms').querySelectorAll('[aria-pressed=true]'))b.click()
 sent=null
 await $('settings').onsubmit(event)
 check(!sent&&$('msg').textContent.includes('one day'),'require a weekday')
 $('alarms').querySelector('.days button').click()
 await $('settings').onsubmit(event)
 check(sent.pages.join(',')==='1,0,3,4,5,6,7,8,9'&&sent.theme===2&&sent.interval===15,'save')
 check(sent.latitude===-33.5&&sent.longitude===151.25,'coordinates')
 check(sent.placeName==='Sydney','place name')
 check(sent.dimMode===2 && sent.dimStart===1320 && sent.dimEnd===435,'scheduled dimming')
 check(sent.sleepEnabled && sent.sleepStart===1380 && sent.sleepEnd===390 && sent.dayLevel===77 && sent.nightLevel===9,'sleep settings')
 check(sent.durations.join(',')==='3,300,42,15,15,15,15,15,15,27','durations by page ID')
 document.querySelectorAll('#pages input').forEach(x=>x.checked=false)
 sent=null
 await $('settings').onsubmit(event)
 check(!sent&&$('msg').textContent==='Select at least one page.','empty selection')
 switchTo('fa')
 check($('msg').textContent.includes('صفحه'),'Persian error')
 window.XMLHttpRequest=class {
  constructor(){this.upload={}}
  open(m,url){check(m==='POST'&&url==='/update','OTA route')}
  setRequestHeader(k,v){check(k==='X-Clock-Key'&&v===key,'OTA key')}
  send(f){upload=f.name;this.responseText='installed';this.onloadend()}
 }
 const files=new DataTransfer()
 files.items.add(new File(['test'],'firmware.bin'))
 $('file').files=files.files
 $('ota').click()
 check(upload==='firmware.bin','OTA upload')
 check($('msg').textContent.includes('دریافت کامل'),'Persian OTA')
 switchTo('en')
 check($('msg').textContent.includes('Upload complete'),'English OTA')
 document.body.dataset.result='PASS'
})().catch(err=>document.body.dataset.result='FAIL '+err.message)
