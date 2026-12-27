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
  try { await action(); }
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
let roomId, host, refreshing = false;
async function refresh() {
  if (!poll || refreshing || !connected) return;
  const current = poll;
  refreshing = true;
  try {await current();}
  catch(e) { if (poll===current) notice(describe(e)); }
  finally {refreshing=false;}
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
  document.body.className = 'inside';
  roomId = '';
  host = false;
  screen.innerHTML = `
    <div class="heading row"><h2>Sảnh làng</h2><span class="push username">${escape(user)}</span><button id="logout">Đăng xuất</button></div>
    <div class="columns">
      <section class="panel"><div class="row"><h3>Danh sách phòng</h3><button class="push" id="refresh">Làm mới</button></div>
        <div id="rooms"></div>
      </section>
      <aside class="stack">
        <form id="create" class="panel"><h3>Tạo phòng</h3><label>Chế độ<select id="mode">${modes}</select></label>
          <button class="primary">Tạo phòng</button></form>
        <form id="join" class="panel"><label>Vào bằng mã phòng<input inputmode="numeric" maxlength="10" pattern="[0-9]+" id="code" placeholder="Nhập mã phòng" required></label><button>Vào phòng</button></form>
      </aside>
    </div>`;
  $('#logout').onclick = () => run(logout);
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
    await waiting();
  });
}
function leave() {
  run(async () => { await send('ROOM_LEAVE'); await lobby(); });
}
async function waiting() {
  document.body.className='inside';
  screen.innerHTML = `
    <div class="row heading"><h2>Phòng #${roomId}</h2><button class="push" id="leave">Rời phòng</button></div>
    <div class="columns"><section class="panel"><h3 id="count">Người chơi</h3><div id="players"></div></section>
      <aside class="panel stack"><label>Chế độ<select id="mode">${modes}</select></label>
        <p id="hint"></p><button class="primary" id="ready" disabled>Sẵn sàng</button>
        <button id="start" hidden>Bắt đầu ván</button></aside></div>`;
  $('#leave').onclick=leave;
  const act = cmd => run(async () => { await send(cmd); await roomInfo(); });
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
  if(document.activeElement!==$('#mode') || !host) $('#mode').value=mode;
  $('#count').textContent=`Người chơi · ${people.length}/${max}`;
  update('#players',people.map(([name,h,r])=>`<div class="row room">
    <span class="avatar">${name[0].toUpperCase()}</span><span class="username">${escape(name)}${name===user?' (Bạn)':''}</span>
    ${h==='1'?'<strong>Chủ phòng</strong>':''}<span class="push ${r==='1'?'green':''}">${r==='1'?'Sẵn sàng':'Đang chờ'}</span></div>`).join(''));
  $('#ready').disabled=false;
  $('#ready').dataset.action=ready?'UNREADY':'READY';
  $('#ready').textContent=ready?'Hủy sẵn sàng':'Sẵn sàng';
  $('#start').hidden=!host;
  $('#start').disabled=people.length<min || !allReady;
  $('#hint').textContent=people.length<min?`Cần thêm ${min-people.length} người để bắt đầu.`:
    !allReady?'Tất cả người chơi cần sẵn sàng.':host?'Có thể bắt đầu ván.':'Chờ chủ phòng bắt đầu.';
  try {
    const state=await send('STATE');
    if(poll===roomInfo) await startGame(state);
  } catch(e) {if(e.message!=='GAME_NOT_STARTED') throw e;}
}
async function startGame() {
  poll=null;
  screen.innerHTML='<section class="panel"><h2>Ván đã bắt đầu</h2><button id="leave">Rời phòng</button></section>';
  $('#leave').onclick=leave;
}
