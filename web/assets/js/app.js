import {Link, GameError} from './link.js';

const $ = selector => document.querySelector(selector);
const screen = $('#screen');
let user = '', connected = false, busy = false, poll = null, noticeTimer;
const errors = {
  INVALID_CREDENTIALS:'Tên đăng nhập hoặc mật khẩu chưa đúng.',
  ACCOUNT_IN_USE:'Tài khoản đang mở ở một cửa sổ khác.',
  USER_EXISTS:'Tên này đã có người dùng.', DISCONNECTED:'Mất kết nối. Hãy tải lại trang để đăng nhập.',
  BACKEND_UNAVAILABLE:'Không kết nối được máy chủ C.', SERVER_FULL:'Máy chủ đã đầy.',
  INVALID_ARGUMENTS:'Dữ liệu không hợp lệ.', NOT_AUTHENTICATED:'Bạn cần đăng nhập.'
};
function notice(text) {
  const el = $('#notice');
  clearTimeout(noticeTimer);
  el.textContent = text;
  el.hidden = !text;
  noticeTimer = setTimeout(() => el.hidden = true, 4200);
}
function describe(error) {
  return errors[error.message] || (error instanceof GameError ? error.message : 'Không thể thực hiện thao tác.');
}
const link = new Link('ws://' + location.host + '/ws', () => {
  connected = false;
  poll = null;
  $('#status').textContent = 'Mất kết nối';
  $('#status').className = '';
  $('#guide').close();
  screen.innerHTML = '<section class="panel lost"><h2>Mất kết nối</h2><p>Kiểm tra server C và gateway. Bạn cần đăng nhập lại khi kết nối bị ngắt.</p><button class="primary" id="reload">Kết nối lại</button></section>';
  $('#reload').onclick = () => location.reload();
});
const send = line => link.command(line);
link.socket.onopen = async () => {
  try {
    if (await send('PING') !== 'OK PONG') return link.socket.close();
    connected = true;
    $('#status').textContent = 'Đã kết nối';
    $('#status').className = 'online';
    if ($('#enter')) $('#enter').disabled = false;
  } catch (e) { notice(describe(e)); }
};
async function run(action) {
  if (busy || !connected) return;
  busy = true;
  const view=poll;
  try {
    if (pendingRefresh) await pendingRefresh;
    if (connected && poll===view) await action();
  }
  catch (e) { notice(describe(e)); }
  finally { busy = false; }
}
const roles = {
  WOLF:['Ma Sói','Cùng bầy chọn người ngoài phe để tấn công mỗi đêm.'],
  SEER:['Tiên tri','Mỗi đêm soi một người để biết họ có phải Sói không.'],
  WITCH:['Phù thủy','Có một bình cứu và một bình độc mỗi ván. Có thể dùng cả hai trong một đêm.'],
  HUNTER:['Thợ săn','Khi bị Sói cắn chết hoặc bị treo cổ, chọn một người để bắn. Trúng độc thì mất lượt bắn.'],
  GUARD:['Bảo vệ','Chặn đòn của Sói. Được tự bảo vệ, nhưng không chọn cùng người hai đêm liên tiếp.'],
  VILLAGER:['Dân làng','Thảo luận và bỏ phiếu để tìm ra Sói.']
};
$('#rules').innerHTML = Object.entries(roles).map(([key,[name,desc]]) =>
  '<article><i class="portrait '+key+'"></i><div><strong>'+name+'</strong><br>'+desc+'</div></article>').join('');
$('#help').onclick = () => $('#guide').showModal();

function auth(register = false) {
  document.body.className = 'welcome';
  poll = null;
  user = '';
  screen.innerHTML = [
    '<div class="wordmark"><h1>Ma Sói</h1><div class="ornament">Werewolf Online</div></div>',
    '<section class="panel login"><div class="crest"><span>✦</span></div>',
    '<h2>'+(register?'Tạo tài khoản':'Đăng nhập')+'</h2>',
    '<form id="auth"><label>Tên tài khoản<input name="username" autocomplete="username" placeholder="Tên của bạn" required maxlength="24"></label>',
    '<label>Mật khẩu<div class="password"><input type="password" name="password" required maxlength="64" autocomplete="'+(register?'new':'current')+'-password" placeholder="Nhập mật khẩu"><button type="button" id="show">Hiện</button></div></label>',
    register?'<label>Nhập lại mật khẩu<input name="repeat" type="password" required maxlength="64" autocomplete="new-password" placeholder="Xác nhận mật khẩu"></label>':'',
    '<small id="error" role="alert"></small>',
    '<button class="primary" id="enter">'+(register?'Đăng ký và vào làng':'Vào làng')+' <span>→</span></button></form>',
    '<p class="switch">'+(register?'Đã có tài khoản?':'Chưa có tài khoản?')+' <button id="switch">'+(register?'Đăng nhập':'Đăng ký')+'</button></p></section>'
  ].join('');
  const form = $('#auth'), enter = $('#enter'), err = $('#error');
  enter.disabled = !connected;
  $('#switch').onclick = () => { if (!busy) auth(!register); };
  $('#show').onclick = e => {
    const field = form.elements.password;
    field.type = field.type === 'password' ? 'text' : 'password';
    e.target.textContent = field.type === 'password' ? 'Hiện' : 'Ẩn';
  };
  form.onsubmit = e => {
    e.preventDefault();
    const f = form.elements, name = f.username.value.trim(), pass = f.password.value;
    if (!/^[A-Za-z0-9_]{3,24}$/.test(name)) {
      err.textContent = 'Dùng 3–24 ký tự gồm chữ không dấu, số hoặc dấu gạch dưới.'; return;
    }
    if (!/^[!-~]{8,64}$/.test(pass)) {
      err.textContent = 'Dùng 8–64 ký tự ASCII, không có khoảng trắng.'; return;
    }
    if (register && f.repeat.value !== pass) {err.textContent = 'Mật khẩu nhập lại chưa khớp.';return;}
    run(async () => {
      enter.disabled = true;
      err.textContent = '';
      try {
        if (register) await send('REGISTER '+name+' '+pass);
        await send('LOGIN '+name+' '+pass);
        user = name;
        form.reset();
        await lobby();
      } catch (error) { err.textContent = describe(error); }
      finally { enter.disabled = false; }
    });
  };
}
auth();
async function logout() {
  await send('LOGOUT');
  auth();
}

Object.assign(errors,{
  ROOM_NOT_FOUND:'Phòng không còn tồn tại.',ROOM_FULL:'Phòng đã đầy.',
  ROOM_LIMIT:'Máy chủ đang có đủ 16 phòng.',GAME_IN_PROGRESS:'Phòng đã bắt đầu ván.',
  NOT_ENOUGH_PLAYERS:'Phòng chưa đủ người.',NOT_ALL_READY:'Cần tất cả người chơi sẵn sàng.',
  NOT_HOST:'Chỉ chủ phòng được thực hiện.',NOT_IN_ROOM:'Bạn đã rời phòng.'
});
const modeLimits = [null,[6,8],[8,12],[10,12]];
const modes = [1,2,3].map(m => `<option value="${m}">${m} Sói · ${modeLimits[m].join('–')} người</option>`).join('');
const escape = text => String(text).replaceAll('&','&amp;').replaceAll('<','&lt;')
  .replaceAll('>','&gt;').replaceAll('"','&quot;').replaceAll("'",'&#39;');
let roomId, host, pendingRefresh, solo=false;
const soloModes=[1,2,3].map(m=>`<option value="${m}">${m} Sói · Bạn + ${modeLimits[m][0]-1} bot</option>`).join('');
async function refresh() {
  if (!poll || busy || pendingRefresh || !connected) return;
  const current = poll;
  pendingRefresh = current();
  try {await pendingRefresh;}
  catch(e) { if (poll===current) notice(describe(e)); }
  finally {pendingRefresh=null;}
}
setInterval(() => { if (!busy) refresh(); }, 1000);
function update(selector, markup) {
  const node = $(selector);
  if (node && node._last !== markup) {
    node.innerHTML = markup;
    node._last = markup;
  }
}
async function lobby() {
  game=null;
  solo=false;
  document.body.className = 'inside';
  roomId = '';
  host = false;
  screen.innerHTML = `
    <div class="heading row"><h2>Sảnh làng</h2><span class="push username">${escape(user)}</span><button id="logout">Đăng xuất</button></div>
    <div class="columns">
      <div class="stack">
      <section class="panel training"><div class="row">
        <div><h3>Chơi với bot</h3><p>Phòng riêng · Một người chơi</p></div>
        <select id="soloMode" aria-label="Chế độ chơi với bot">${soloModes}</select>
        <button id="solo" class="primary">Chơi với bot</button>
      </div></section>
      <section class="panel"><div class="row"><h3>Danh sách phòng</h3><button class="push" id="refresh">Làm mới</button></div>
        <div id="rooms"></div>
      </section></div>
      <aside class="stack">
        <form id="create" class="panel"><h3>Tạo phòng</h3><label>Chế độ<select id="mode">${modes}</select></label>
          <button class="primary">Tạo phòng</button></form>
        <form id="join" class="panel"><label>Vào bằng mã phòng<input inputmode="numeric" maxlength="10" pattern="[0-9]+" id="code" placeholder="Nhập mã phòng" required></label><button>Vào phòng</button></form>
      </aside>
    </div>`;
  $('#logout').onclick = () => run(logout);
  $('#solo').onclick = () => enterRoom('SOLO '+$('#soloMode').value);
  $('#refresh').onclick = refresh;
  $('#create').onsubmit = e => {e.preventDefault(); enterRoom('ROOM_CREATE '+$('#mode').value);};
  $('#join').onsubmit = e => {e.preventDefault(); enterRoom('ROOM_JOIN '+$('#code').value);};
  $('#rooms').onclick = e => {
    if (e.target.dataset.join) enterRoom('ROOM_JOIN '+e.target.dataset.join);
  };
  poll = listRooms;
  await listRooms();
}
async function listRooms() {
  const data = (await send('ROOM_LIST')).split(' ').slice(2);
  if (poll !== listRooms) return;
  update('#rooms',data.map(entry => {
    const [id,m,count] = entry.split(':'), max = modeLimits[m][1];
    return `<div class="row room"><strong>Phòng #${id}</strong><span>${m} Sói</span><span>${count}/${max}</span>
      <button class="push" data-join="${id}" ${+count>=max?'disabled':''}>${+count>=max?'Đã đầy':'Tham gia'}</button></div>`;
  }).join('') || '<div class="empty"><span class="moon"></span><h3>Chưa có phòng nào</h3><p>Tạo phòng để mời bạn bè cùng chơi.</p></div>');
}
function enterRoom(cmd) {
  run(async () => {
    roomId = (await send(cmd)).split(' ')[2];
    solo=cmd.startsWith('SOLO ');
    await waiting();
  });
}
function leave() {
  run(async () => { await send('ROOM_LEAVE'); await lobby(); });
}
async function waiting() {
  game=null;
  document.body.className='inside';
  screen.innerHTML = `
    <div class="row heading"><h2>${solo?'Phòng tập':'Phòng'} #${roomId}</h2><button class="push" id="leave">Rời phòng</button></div>
    <div class="columns"><section class="panel"><h3 id="count">Người chơi</h3><div id="players"></div></section>
      <aside class="panel stack"><label>Chế độ<select id="mode">${solo?soloModes:modes}</select></label>
        <p id="hint"></p><button class="primary" id="ready" disabled>Sẵn sàng</button>
        <button id="start" hidden>Bắt đầu ván</button></aside></div>`;
  $('#leave').onclick=leave;
  const act = cmd => run(async () => {
    try { await send(cmd); }
    finally { if (poll===roomInfo) await roomInfo(); }
  });
  $('#ready').hidden=solo;
  if(solo) $('#start').className='primary';
  $('#ready').onclick=() => act($('#ready').dataset.action);
  $('#start').onclick=() => act('START');
  $('#mode').onchange=() => act('ROOM_MODE '+$('#mode').value);
  poll=roomInfo;
  await roomInfo();
}
async function roomInfo() {
  const info=(await send('ROOM_INFO')).split(' ');
  if (poll!==roomInfo || info[2]!==roomId) return;
  const mode=info[3], people=info.slice(5).map(item=>item.split(':'));
  const mine=people.find(p=>p[0]===user);
  host=mine[1]==='1';
  const ready=mine[2]==='1', [min,max]=modeLimits[mode];
  const allReady=people.every(p=>p[2]==='1');
  $('#mode').disabled=!host;
  if(document.activeElement!==$('#mode') || !host || busy) $('#mode').value=mode;
  $('#count').textContent=`Người chơi · ${people.length}/${solo?min:max}`;
  update('#players',people.map(([name,h,r])=>`<div class="row room">
    <span class="avatar">${name[0].toUpperCase()}</span><span class="username">${escape(name)}${name===user?' (Bạn)':''}</span>
    ${h==='1'?'<strong>Chủ phòng</strong>':''}<span class="push ${r==='1'?'green':''}">${r==='1'?'Sẵn sàng':'Đang chờ'}</span></div>`).join(''));
  $('#ready').disabled=false;
  $('#ready').dataset.action=ready?'UNREADY':'READY';
  $('#ready').textContent=ready?'Hủy sẵn sàng':'Sẵn sàng';
  $('#start').hidden=!host;
  $('#start').disabled=people.length<min || !allReady;
  $('#hint').textContent=solo?'Các bot đã sẵn sàng. Bạn có thể chuyển lượt sớm trong ván.':people.length<min?`Cần thêm ${min-people.length} người để bắt đầu.`:
    !allReady?'Tất cả người chơi cần sẵn sàng.':host?'Có thể bắt đầu ván.':'Chờ chủ phòng bắt đầu.';
  try {
    const state=await send('STATE');
    if(poll===roomInfo) await startGame(state);
  } catch(e) {if(e.message!=='GAME_NOT_STARTED') throw e;}
}

import {roster,parseState,skillFor,canPick,parseChat} from './play.js';
Object.assign(errors,{
  UNKNOWN_COMMAND:'Hãy biên dịch và khởi động lại server C với bản M7.',
  SOLO_ONLY:'Chỉ dùng được trong phòng tập.',
  WRONG_PHASE:'Đã chuyển giai đoạn.', WRONG_STAGE:'Đã hết lượt hành động.',
  WRONG_ROLE:'Vai của bạn không thể thực hiện hành động này.',
  NOT_ALIVE:'Bạn đã bị loại.', INVALID_TARGET:'Mục tiêu không hợp lệ.',
  ALREADY_USED:'Bạn đã dùng kỹ năng này.', REPEAT_GUARD:'Không thể bảo vệ cùng người hai đêm liên tiếp.'
});
const labels={SUSPECT:'Nêu nghi vấn',WOLF_TARGET:'Cắn',SEER_CHECK:'Soi',GUARD_TARGET:'Bảo vệ',WITCH_POISON:'Đầu độc',
  HUNTER_SHOT:'Bắn',VOTE:'Bỏ phiếu loại'};
const phases={ACTIONS:'Đêm xuống',WITCH:'Lượt Phù thủy',HUNTER:'Lượt Thợ săn',
  DAY_HUNTER:'Lượt Thợ săn',DAY_DISCUSSION:'Thảo luận',DAY_VOTE:'Bỏ phiếu'};
let game;
async function startGame(state) {
  const names=roster(await send('ROSTER'));
  const me=[...names].find(([,n])=>n===user)[0];
  const role=(await send('ROLE')).split(' ')[2];
  const mine=parseState(state,names).players.find(p=>p.id===me);
  const team=role==='WOLF' && mine.alive && mine.online?(await send('WOLF_TEAM')).split(' ').slice(2):[];
  if(poll!==roomInfo) return;
  game={names,me,role,team,channel:'public',cursor:{public:'0',wolves:'0'},lines:{public:[],wolves:[]},
    selected:'',key:'',intel:[],action:'',phase:'',guard:'',guardRound:0};
  screen.innerHTML=`<div class="row heading"><h3>${solo?'Phòng tập':'Phòng'} #${roomId}</h3><span class="username push">${escape(user)}</span>
    <button id="nextStep" hidden>Chuyển lượt →</button><button id="leave">Rời phòng</button></div>
    <div class="tabletop">
      <section class="panel identity">
        <button id="flip" aria-pressed="false" aria-label="Hiện hoặc ẩn vai của bạn"><i class="cardback"></i></button>
        <div><h3 id="myrole">Vai bí mật</h3><p id="power">Chạm vào thẻ để xem vai.</p><p id="intel"></p></div>
      </section>
      <section class="arena">
        <div class="ring"><div class="dial"><span id="round"></span><h3 id="phase"></h3><b id="time"></b></div><div id="seats"></div></div>
        <div class="actions panel"><p id="prompt"></p><div class="row"><button id="heal" hidden></button><button class="primary" id="act" hidden></button></div><span id="receipt" role="status"></span></div>
      </section>
      <section class="panel chat"><div class="row"><button id="public">Dân làng</button><button id="wolves" hidden>Bầy Sói</button></div>
        <div id="log" role="log" aria-live="polite"></div>
        <form id="chat"><input aria-label="Tin nhắn" placeholder="Viết tin nhắn" autocomplete="off" maxlength="240" disabled><button disabled>Gửi</button></form>
      </section>
    </div>`;
  $('#leave').onclick=()=>{if(confirm('Rời phòng sẽ mất quyền quay lại ván này. Rời phòng?')) leave();};
  $('#nextStep').onclick=()=>{
    const key=game.key;
    if(!solo || !key) return;
    if(game.selected && !confirm('Bạn chưa xác nhận mục tiêu. Vẫn chuyển lượt?')) return;
    run(async()=>{
      if(poll!==play || key!==game.key) return;
      $('#nextStep').disabled=true;
      try { await send('SOLO_NEXT '+key); }
      finally {
        if(poll===play) await play();
        if(poll===play) $('#nextStep').disabled=false;
      }
    });
  };
  $('#flip').onclick=()=>{
    game.visible=!game.visible;
    $('#flip').setAttribute('aria-pressed',String(game.visible));
    $('#flip i').className=game.visible?'portrait '+role:'cardback';
    $('#myrole').textContent=game.visible?roles[role][0]:'Vai bí mật';
    $('#power').textContent=game.visible?roles[role][1]:'Chạm vào thẻ để xem vai.';
    showIntel();
  };
  $('#seats').onclick=e=>{
    const target=e.target.closest('button[data-seat]');
    if (!target || target.disabled) return;
    game.selected=target.dataset.seat;
    paintSeats();
  };
  $('#act').onclick=()=>{
    const g=game, id=g.selected, action=g.action, key=g.key;
    return run(async()=>{
      if(g!==game || key!==g.key) return;
      if (!action || !id) return;
      const name=g.names.get(id);
      if(action==='SUSPECT'){
        await send('CHAT Tôi nghi @'+name);
        g.selected='';
        $('#receipt').textContent='Đã nêu nghi vấn. Hãy bỏ phiếu ở lượt sau.';
        paintSeats();
        await readChat(g,'public');
        return;
      }
      const reply=await send(action+' '+id);
      if (action==='SEER_CHECK') {
        g.intel.push(`${name} thuộc phe ${reply==='OK SEER WOLF'?'Sói':'Dân'}.`);
        g.seen=key;
        showIntel();
      }
      if (action==='GUARD_TARGET') {g.guard=id;g.guardRound=Number(g.round);}
      if (key===g.key && poll===play) {
        g.selected='';
        $('#receipt').textContent=`Đã chọn ${name}.`;
        if (action==='SEER_CHECK') g.action='';
        paintSeats();
      }
    });
  };
  $('#heal').onclick=()=>run(async()=>{
    const g=game;
    await send('WITCH_SAVE');
    g.saved=true;
    if(poll===play) {$('#heal').hidden=true;$('#receipt').textContent='Đã chọn dùng bình cứu.';}
  });
  for (const ch of ['public','wolves']) $('#'+ch).onclick=()=>{
    game.channel=ch;
    $('#chat input').value='';
    chatView(true);
  };
  $('#chat').onsubmit=e=>{
    e.preventDefault();
    const input=$('#chat input'), text=input.value.trim();
    if(input.disabled || !text) return;
    if(new TextEncoder().encode(text).length>240) return notice('Tin nhắn vượt quá 240 byte.');
    const ch=game.channel;
    run(async()=>{
      await send((ch==='wolves'?'WOLF_CHAT ':'CHAT ')+text);
      if (input.value.trim()===text) input.value='';
      if(poll===play) await readChat(game,ch);
    });
  };
  poll=play;
  await play(state);
}
function showIntel(){
  const g=game;
  const info=g.role==='WOLF'?['Bầy Sói: '+g.team.map(id=>g.names.get(id)).join(', ')]:g.intel;
  $('#intel').textContent=g.visible?info.join(' '):'';
}
function paintSeats(){
  const g=game;
  const action=g.action;
  const chosen=g.players.find(p=>p.id===g.selected);
  update('#seats',g.players.map((p,i)=>{
    const a=2*Math.PI*i/g.players.length;
    const pick=canPick(action,p,g.me,g.team) &&
      !(action==='GUARD_TARGET' && g.guardRound===Number(g.round)-1 && g.guard===p.id);
    const cls=[p.alive?'':'dead',p.id===g.selected?'selected':'',p.id===g.me?'self':''].join(' ');
    return `<button class="seat ${cls}" data-seat="${p.id}" title="${escape(p.name)}" style="--x:${50+42*Math.sin(a)}%;--y:${50-42*Math.cos(a)}%" ${pick?'':'disabled'}>
      <span>${p.alive?p.name.charAt(0).toUpperCase():'×'}</span><b>${escape(p.name)}</b>
      <small>${!p.alive?'Đã loại':!p.online?'Ngoại tuyến':p.id===g.me?'Bạn':''}</small></button>`;
  }).join(''));
  $('#act').hidden=!action;
  $('#act').disabled=!chosen;
  $('#act').textContent=action?labels[action]+(chosen?' · '+chosen.name:''):'';
}
function chatView(force=false) {
  const g=game, wolf=g.channel==='wolves';
  $('#wolves').hidden=g.role!=='WOLF'||!g.alive;
  for(const ch of ['public','wolves']) $('#'+ch).setAttribute('aria-pressed',String(ch===g.channel));
  const allowed=g.alive&&(wolf?g.phase==='NIGHT':g.phase==='DAY_DISCUSSION');
  $('#chat input').disabled=$('#chat button').disabled=!allowed;
  $('#chat input').placeholder=allowed?'Viết tin nhắn':!g.alive?'Chỉ xem':wolf?'Chat vào ban đêm':'Chờ thảo luận';
  const log=$('#log'), last=log.scrollHeight-log.scrollTop-log.clientHeight<42;
  update('#log',g.lines[g.channel].map(m=>`<p><strong>${escape(g.names.get(m.id))}</strong> ${escape(m.text)}</p>`).join('')||'<p>Chưa có tin nhắn.</p>');
  if(force||last) log.scrollTop=log.scrollHeight;
}
async function readChat(g,ch) {
  for(let n=0;n<8 && poll===play && g===game;n++){
    const reply=await send((ch==='wolves'?'WOLF_READ ':'CHAT_READ ')+g.cursor[ch]);
    const m=parseChat(reply);
    if(!m) break;
    if(BigInt(m.seq)<=BigInt(g.cursor[ch])) break;
    g.cursor[ch]=m.seq;
    g.lines[ch].push(m);
    if(g.lines[ch].length>32) g.lines[ch].shift();
  }
  if (poll===play && g===game) chatView();
}
async function play(state) {
  const g=game;
  try {
    const snapshot=parseState(state || await send('STATE'),g.names);
    const {phase,round,players}=snapshot;
    if(g!==game || poll!==play) return;
    if(phase==='GAME_OVER') return await finish(snapshot);
    const [, , step,ms]=(await send(phase==='NIGHT'?'NIGHT_INFO':'TIMER')).split(' ');
    if (phase!=='NIGHT' && step!==phase) return;
    const alive=players.find(p=>p.id===g.me).alive;
    let action=skillFor(phase,step,g.role,alive), witch;
    if(solo && phase==='DAY_DISCUSSION' && alive) action='SUSPECT';
    if(action==='WITCH_POISON') witch=(await send('WITCH_INFO')).split(' ').slice(2);
    if(poll!==play||g!==game) return;
    const key=round+'-'+step;
    if(key!==g.key){
      $('#nextStep').hidden=!solo;
      g.selected='';
      $('#receipt').textContent='';
      if(phase!==g.phase) {
        g.channel=(phase==='NIGHT' && g.role==='WOLF' && alive)?'wolves':'public';
        $('#chat input').value='';
      }
    }
    if(!alive) {g.channel='public';$('#chat input').value='';}
    if(g.seen===key || (witch && witch[2]==='0')) action='';
    Object.assign(g,{phase,round,players,key,alive,action});
    document.body.className=phase==='NIGHT'?'night':'day';
    $('#phase').textContent=phases[step];
    $('#round').textContent='Vòng '+round;
    $('#time').textContent=Math.ceil(+ms/1000)+'s';
    $('#heal').hidden=true;
    let hint=action?'Chọn người để '+labels[action].toLowerCase()+'.':
      !alive?'Bạn đã bị loại. Hãy theo dõi ván đấu.':
      step==='DAY_DISCUSSION'?'Hãy thảo luận để tìm ra Sói.':g.seen===key?'Mở thẻ vai để xem kết quả soi.':'Chờ người chơi khác hành động.';
    if(witch){
      const [id,canSave]=witch;
      hint=id==='0'?'Sói không chọn được nạn nhân.':'Sói tấn công '+g.names.get(id)+'.';
      if(action) hint+=' Chọn người nếu muốn dùng độc.';
      $('#heal').hidden=id==='0'||canSave==='0'||g.saved===true;
      $('#heal').textContent='Cứu '+(g.names.get(id)||'');
    }
    if(action==='SUSPECT') hint='Chọn người để nêu nghi vấn trong chat. Bot sẽ cân nhắc khi bỏ phiếu.';
    if(solo && action==='WOLF_TARGET' && g.team.length>1) hint='Chọn nạn nhân. Các Sói máy sẽ theo bạn.';
    $('#prompt').textContent=hint;
    paintSeats();
    chatView();
    await readChat(g,g.channel);
  } catch(e) {
    if(poll!==play||game!==g) return;
    if(e.message==='GAME_NOT_STARTED') return waiting();
    if(!['WRONG_PHASE','WRONG_STAGE','NOT_ALIVE'].includes(e.message)) throw e;
  }
}
function setResultHost(info) {
  host=info.split(' ').slice(5).some(token=>token.startsWith(user+':1:'));
  $('#again').hidden=!host;
  $('#resultHint').textContent=solo?'Bạn có thể đổi số Sói ở phòng chờ trước ván mới.':host?'Chơi lại sẽ đưa mọi người về phòng chờ.':'Chờ chủ phòng mở lại ván hoặc rời phòng.';
}
async function watchResults() {
  try {
    await send('STATE');
    const info=await send('ROOM_INFO');
    if(poll===watchResults) setResultHost(info);
  } catch(e) {
    if(poll!==watchResults) return;
    if(e.message==='GAME_NOT_STARTED') return waiting();
    throw e;
  }
}
async function finish(snapshot) {
  const g=game;
  const [result,reveal,info]=await Promise.all([send('RESULT'),send('REVEAL'),send('ROOM_INFO')]);
  if(poll!==play || game!==g) return;
  const village=result==='OK RESULT VILLAGE', revealed=roster(reveal);
  const won=role=>village===(role!=='WOLF');
  document.body.className=village?'day':'night';
  screen.innerHTML=`<section class="panel outcome">
    <div class="ornament">Phòng #${roomId} · Vòng ${snapshot.round}</div>
    <h2>${village?'Dân làng chiến thắng':'Ma Sói chiến thắng'}</h2>
    <p>${won(g.role)?'Bạn đã thắng cùng đồng đội.':'Phe của bạn đã thua ván này.'}</p>
    <div class="reveals">${snapshot.players.map(p=>{
      const role=revealed.get(p.id);
      return `<article class="${won(role)?'winner':''}"><i class="portrait ${role}"></i>
        <div><b>${escape(p.name)}${p.id===g.me?' (Bạn)':''}</b>
        <strong>${roles[role][0]}</strong><small>${p.alive?'Còn sống':'Đã loại'}</small></div></article>`;
    }).join('')}</div>
    <div class="row"><button id="leave">Rời phòng</button><button id="again" class="primary" hidden>Chơi lại</button></div>
    <p id="resultHint"></p></section>`;
  $('#leave').onclick=leave;
  $('#again').onclick=()=>run(async()=>{await send('REMATCH'); await waiting();});
  setResultHost(info);
  poll=watchResults;
}
