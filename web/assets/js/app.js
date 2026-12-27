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
async function lobby() {
  screen.innerHTML = '<section class="panel lost"><h2>Chào '+user+'</h2><button id="logout">Đăng xuất</button></section>';
  $('#logout').onclick = () => run(logout);
}
