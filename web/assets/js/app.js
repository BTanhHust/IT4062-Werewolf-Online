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
let roomId, host, pendingRefresh, solo=false, manual=true;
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
        <label ${solo?'':'hidden'}>Vai của bạn<select id="practice"><option value="NONE">Ngẫu nhiên</option>
          ${Object.entries(roles).map(([code,[name]])=>`<option value="${code}">${name}</option>`).join('')}
        </select></label>
        <label class="pace" ${solo?'':'hidden'}><input type="checkbox" id="manual" ${manual?'checked':''}> Chuyển lượt thủ công</label>
        <p id="hint"></p><button class="primary" id="ready" disabled>Sẵn sàng</button>
        <button id="start" hidden>Bắt đầu ván</button></aside></div>`;
  $('#leave').onclick=leave;
  const act = cmd => run(async () => {
    try {
      if(solo && cmd==='START') {
        manual=$('#manual').checked;
        await send('SOLO_ROLE '+($('#practice').value || 'NONE'));
        await send('SOLO_CLOCK '+(manual?'MANUAL':'AUTO'));
      }
      await send(cmd);
    }
    finally { if (poll===roomInfo) await roomInfo(); }
  });
  $('#ready').hidden=solo;
  $('#manual').onchange=()=>{manual=$('#manual').checked; updatePace();};
  if(solo) $('#start').className='primary';
  $('#ready').onclick=() => act($('#ready').dataset.action);
  $('#start').onclick=() => act('START');
  $('#mode').onchange=() => act('ROOM_MODE '+$('#mode').value);
  poll=roomInfo;
  await roomInfo();
}
function updatePace(){
  $('#hint').textContent=manual?
    'Ván chờ bạn ở từng bước. Sau khi hành động, bấm nút chuyển sang bước tiếp theo.':
    'Hết giờ, ván tự chuyển bước. Bạn cũng có thể chuyển sớm.';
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
  if(solo) updatePace();
  else $('#hint').textContent=people.length<min?`Cần thêm ${min-people.length} người để bắt đầu.`:
    !allReady?'Tất cả người chơi cần sẵn sàng.':host?'Có thể bắt đầu ván.':'Chờ chủ phòng bắt đầu.';
  try {
    const state=await send('STATE');
    if(poll===roomInfo) await startGame(state);
  } catch(e) {if(e.message!=='GAME_NOT_STARTED') throw e;}
}

import {roster,parseState,parseChat,parseBallot,voteReport,seerReport,targetable,stepAction} from './play.js?v=71';
Object.assign(errors,{
  UNKNOWN_COMMAND:'Hãy biên dịch và khởi động lại server C với bản M7.1.',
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
    selected:'',key:'',intel:[],action:'',phase:'',guard:'',guardRound:0,
    done:'',receipt:'',saved:false,visible:solo,ballot:null};
  screen.innerHTML=`<div class="row heading"><h3>${solo?'Phòng tập':'Phòng'} #${roomId}</h3><span class="username push">${escape(user)}</span>
    <button id="leave">Rời phòng</button></div>
    <div class="tabletop">
      <section class="panel identity">
        <button id="flip" aria-pressed="false" aria-label="Hiện hoặc ẩn vai của bạn"><i class="cardback"></i></button>
        <div class="roleDetail"><h3 id="myrole">Vai bí mật</h3><p id="power">Chạm vào thẻ để xem vai.</p><p id="intel"></p></div>
      </section>
      <section class="arena">
        <section class="actions panel" aria-label="Hành động trong lượt">
          <div class="actionTitle"><strong id="stepLabel"></strong><span id="timing"></span></div>
          <p id="prompt"></p>
          <div class="row controls">
            <select id="target" aria-label="Chọn mục tiêu" hidden></select>
            <button class="primary" id="act" hidden></button><button id="heal" hidden></button>
          </div>
          <div id="voteStatus" role="status" hidden></div>
          <div id="receipt" role="status"></div>
          <button id="nextStep" hidden>Chuyển lượt →</button>
        </section>
        <div class="ring"><div class="dial"><span id="round"></span><h3 id="phase"></h3><b id="time"></b></div><div id="seats"></div></div>
      </section>
      <section class="panel chat"><div class="row"><button id="public">Dân làng</button><button id="wolves" hidden>Bầy Sói</button></div>
        <div id="tally" role="status" hidden></div>
        <div id="log" role="log" aria-live="polite"></div>
        <form id="chat"><input aria-label="Tin nhắn" placeholder="Viết tin nhắn" autocomplete="off" maxlength="240" disabled><button disabled>Gửi</button></form>
      </section>
    </div>`;
  $('#leave').onclick=()=>{if(confirm('Rời phòng sẽ mất quyền quay lại ván này. Rời phòng?')) leave();};
  $('#nextStep').onclick=()=>{
    const g=game, key=g.key;
    if(!solo || !key || busy) return;
    const skipping=g.selected || (!g.done && g.action && g.action!=='SUSPECT' && !g.healedNow);
    if(skipping){
      const what=g.selected?'Mục tiêu đang chọn chưa được xác nhận.':
        g.action==='VOTE'?'Bạn chưa bỏ phiếu.':'Bạn chưa dùng kỹ năng.';
      if(!confirm(what+' Vẫn kết thúc lượt?')) return;
    }
    return run(async()=>{
      if(poll!==play || g!==game || key!==g.key) return;
      const button=$('#nextStep');
      button.disabled=true;
      try { await send('SOLO_NEXT '+key); }
      finally {
        try {if(poll===play) await play();}
        finally {button.disabled=false;}
      }
    });
  };
  $('#flip').onclick=()=>{game.visible=!game.visible; showIntel();};
  showIntel();
  function selectTarget(id){
    const g=game;
    if(!g || !g.action || !g.players) return;
    const target=g.players.find(p=>p.id===id);
    g.selected=target && targetable(g,target)?id:'';
    paintSeats();
  }
  $('#seats').onclick=e=>{
    const button=e.target.closest('button[data-seat]');
    if(button && !button.disabled) selectTarget(button.dataset.seat);
  };
  $('#target').onchange=e=>selectTarget(e.target.value);
  $('#act').onclick=()=>{
    const g=game, id=g.selected, action=g.action, key=g.key;
    if(!id || !action || busy) return;
    return run(async()=>{
      if(g!==game || key!==g.key || action!==g.action) return notice('Lượt đã đổi. Hãy chọn lại mục tiêu.');
      const name=g.names.get(id);
      const reply=await send(action==='SUSPECT'?'CHAT Tôi nghi @'+name:action+' '+id);
      if(poll!==play || g!==game) return;
      g.selected='';
      g.done=id;
      if(action==='SEER_CHECK'){
        g.intel.push(seerReport(name,g.round,reply));
        g.seen=key;
        g.action='';
        g.visible=true;
        showIntel();
      } else if(action==='VOTE'){
        g.receipt='Đã bỏ phiếu loại '+name+'. Bạn có thể đổi phiếu trước khi chốt.';
        g.ballot=parseBallot(await send('BALLOT'));
      } else if(action==='SUSPECT'){
        g.receipt='Đã nêu nghi vấn về '+name+'. Bạn vẫn cần bỏ phiếu ở lượt sau.';
        await readChat(g,'public');
      } else {
        if(action==='GUARD_TARGET'){g.guard=id;g.guardRound=Number(g.round);}
        const verb={GUARD_TARGET:'bảo vệ',WITCH_POISON:'đầu độc',WOLF_TARGET:'cắn',HUNTER_SHOT:'bắn'};
        g.receipt='Đã chọn '+verb[action]+' '+name+'.';
      }
      if(poll===play && g===game) paintSeats();
    });
  };
  $('#heal').onclick=()=>{
    const g=game, key=g.key;
    return run(async()=>{
      if(game!==g || key!==g.key) return notice('Lượt Phù thủy đã kết thúc.');
      await send('WITCH_SAVE');
      g.saved=g.healedNow=true;
      $('#heal').hidden=true;
      paintSeats();
    });
  };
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
  $('#flip').setAttribute('aria-pressed',String(g.visible));
  $('#flip i').className=g.visible?'portrait '+g.role:'cardback';
  $('#myrole').textContent=g.visible?roles[g.role][0]:'Vai bí mật';
  $('#power').textContent=g.visible?roles[g.role][1]:'Chạm vào thẻ để xem vai.';
  const info=g.role==='WOLF'?['Bầy Sói · '+g.team.map(id=>g.names.get(id)).join(', ')]:g.intel;
  $('#intel').textContent=g.visible?info.join('\n'):'';
  if(g.players) paintControls(g);
}

const nextLabels={ACTIONS:'Sang lượt Phù thủy', WITCH:'Kết thúc đêm', HUNTER:'Chốt phát bắn',
  DAY_DISCUSSION:'Mở bỏ phiếu', DAY_VOTE:'Chốt phiếu', DAY_HUNTER:'Chốt phát bắn'};
const instructions={
  SEER_CHECK:'Chọn một người rồi bấm Soi. Mỗi đêm chỉ được soi một lần.',
  WOLF_TARGET:'Chọn nạn nhân rồi bấm Cắn.',
  GUARD_TARGET:'Chọn người rồi bấm Bảo vệ. Không được lặp lại mục tiêu đêm trước.',
  HUNTER_SHOT:'Bạn có một phát bắn cuối. Chọn người rồi bấm Bắn.',
  SUSPECT:'Đang thảo luận. Nêu nghi vấn chỉ gửi tin nhắn. Bỏ phiếu ở bước sau.',
  VOTE:'Chọn một người còn sống rồi bấm Bỏ phiếu loại.'
};

function paintControls(g){
  const {action,step,witch,alive,done}=g;
  const voting=step==='DAY_VOTE';
  const seen=g.seen===g.key;
  const title=step==='ACTIONS' && (action || seen)?
    'Đêm · '+roles[g.role][0]:phases[step];
  $('#stepLabel').textContent='Vòng '+g.round+' · '+title;
  $('#nextStep').hidden=!solo;
  $('#nextStep').textContent=nextLabels[step]+' →';
  $('#heal').hidden=true;
  const vote=$('#voteStatus');
  vote.hidden=!voting;
  vote.textContent=voting?`${g.ballot.cast}/${g.ballot.eligible} người đã bỏ phiếu`+
    (alive?(done?' · Phiếu của bạn → '+g.names.get(done):' · Bạn chưa bỏ phiếu'):' · Bạn đã bị loại'):'';
  let hint=instructions[action];
  if(!hint){
    if(seen) hint=g.visible?'Chỉ bạn thấy kết quả soi. Úp thẻ để ẩn.':'Lật thẻ để xem lại kết quả soi.';
    else if(!alive) hint='Bạn đã bị loại. Bạn có thể theo dõi ván đấu.';
    else if(step==='DAY_DISCUSSION') hint='Thảo luận trong chat. Hết giờ sẽ chuyển sang bỏ phiếu.';
    else if(step==='ACTIONS' && g.role==='WITCH') hint='Bạn dùng bình ở bước Phù thủy ngay sau lượt này.';
    else if(step==='ACTIONS' && g.role==='HUNTER') hint='Bạn được bắn khi bị Sói cắn chết hoặc bị treo cổ, trừ khi trúng độc.';
    else if(step==='ACTIONS') hint='Dân làng không có kỹ năng đêm. Bạn sẽ thảo luận và bỏ phiếu vào ban ngày.';
    else hint='Lượt này bạn không có hành động.';
  }
  if(solo && action==='WOLF_TARGET' && g.team.length>1) hint='Chọn nạn nhân rồi bấm Cắn. Các Sói máy sẽ theo bạn.';
  if(witch){
    const [id,canSave]=witch;
    hint=id==='0'?'Sói không chọn được nạn nhân.':'Sói tấn công '+g.names.get(id)+'.';
    $('#heal').hidden=id==='0'||canSave==='0'||g.saved;
    $('#heal').textContent='Cứu '+(g.names.get(id)||'');
    if(action) hint+=' Chọn mục tiêu để dùng độc.';
    if(!action && $('#heal').hidden) hint+=' Không còn hành động khả dụng.';
  }
  $('#prompt').textContent=hint;
  const target=$('#target');
  target.hidden=!action;
  if(action){
    const options=g.players.filter(p=>targetable(g,p));
    update('#target','<option value="">Chọn người…</option>'+options.map(p=>
      `<option value="${p.id}">${escape(p.name)}${p.id===g.me?' (Bạn)':''}</option>`).join(''));
    if(target.value!==g.selected) target.value=g.selected;
  }
  const act=$('#act');
  act.hidden=!action;
  act.disabled=!g.selected || (voting && g.selected===done);
  act.textContent=action?(voting && done?'Đổi phiếu':labels[action])+
    (g.selected?' · '+g.names.get(g.selected):''):'';
  const receipt=seen?(g.visible?'Kết quả riêng · '+g.intel.at(-1):'Đã soi thành công.'):g.receipt;
  $('#receipt').textContent=[g.healedNow?'Đã dùng bình cứu.':'',receipt].filter(Boolean).join(' ');
}

function paintSeats(){
  const g=game;
  update('#seats',g.players.map((p,i)=>{
    const a=2*Math.PI*i/g.players.length;
    const selected=p.id===g.selected, picked=p.id===g.done;
    const cls=[p.alive?'':'dead',selected?'selected':'',p.id===g.me?'self':'',picked?'picked':''].join(' ');
    const status=!p.alive?'Đã loại':picked?(g.action==='VOTE'?'Đã bỏ phiếu':'Đã chọn'):
      selected?'Đang chọn':!p.online?'Ngoại tuyến':p.id===g.me?'Bạn':'';
    return `<button class="seat ${cls}" data-seat="${p.id}" title="${escape(p.name)}" aria-pressed="${selected}" style="--x:${50+42*Math.sin(a)}%;--y:${50-42*Math.cos(a)}%" ${targetable(g,p)?'':'disabled'}>
      <span>${p.alive?p.name.charAt(0).toUpperCase():'×'}</span><b>${escape(p.name)}</b>
      <small>${status}</small></button>`;
  }).join(''));
  paintControls(g);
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
    const key=round+'-'+step;
    let witch;
    if(step==='WITCH' && g.role==='WITCH' && alive) witch=(await send('WITCH_INFO')).split(' ').slice(2);
    if(key!==g.key || phase==='DAY_VOTE'){
      g.ballot=parseBallot(await send('BALLOT'));
      if(phase==='DAY_VOTE' && !g.ballot.eligible) return;
    }
    if(poll!==play||g!==game) return;
    const action=stepAction(phase,step,g.role,alive,solo,g.seen===key,witch);
    if(key!==g.key){
      g.selected=g.done=g.receipt='';
      g.healedNow=false;
      if(phase!==g.phase) {
        g.channel=(phase==='NIGHT' && g.role==='WOLF' && alive)?'wolves':'public';
        $('#chat input').value='';
      }
    }
    if(!alive) {g.channel='public';$('#chat input').value='';}
    if(phase==='DAY_VOTE' && g.ballot.mine!=='0') g.done=g.ballot.mine;
    Object.assign(g,{phase,round,players,key,alive,action,step,witch});
    document.body.className=phase==='NIGHT'?'night':'day';
    $('#phase').textContent=phases[step];
    $('#round').textContent='Vòng '+round;
    const clock=solo && manual?'Thủ công':Math.ceil(+ms/1000)+'s';
    $('#time').textContent=clock;
    $('#timing').textContent=clock;
    $('#tally').hidden=g.ballot.day==='0';
    $('#tally').textContent=voteReport(g.ballot,g.names);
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
  const [result,reveal,info,ballot]=await Promise.all([send('RESULT'),send('REVEAL'),send('ROOM_INFO'),send('BALLOT')]);
  if(poll!==play || game!==g) return;
  const village=result==='OK RESULT VILLAGE', revealed=roster(reveal);
  const won=role=>village===(role!=='WOLF');
  document.body.className=village?'day':'night';
  screen.innerHTML=`<section class="panel outcome">
    <div class="ornament">Phòng #${roomId} · Vòng ${snapshot.round}</div>
    <h2>${village?'Dân làng chiến thắng':'Ma Sói chiến thắng'}</h2>
    <p>${won(g.role)?'Bạn đã thắng cùng đồng đội.':'Phe của bạn đã thua ván này.'}</p>
    <p id="lastVote">${escape(voteReport(parseBallot(ballot),g.names))}</p>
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
