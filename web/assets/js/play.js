export function roster(reply) {
  return new Map(reply.split(' ').slice(2).map(entry => entry.split(':')));
}
export function parseState(reply, names) {
  const [, , room, phase, round, ...seats] = reply.split(' ');
  const players = seats.map(seat => {
    const [id,alive,online] = seat.split(':');
    return {id,name:names.get(id),alive:alive==='1',online:online==='1'};
  });
  return {room,phase,round,players};
}
export function skillFor(phase,step,role,alive) {
  if (phase==='DAY_HUNTER' || (phase==='NIGHT' && step==='HUNTER'))
    return role==='HUNTER' && !alive ? 'HUNTER_SHOT' : '';
  if (!alive) return '';
  if (phase==='DAY_VOTE') return 'VOTE';
  if (phase!=='NIGHT') return '';
  if (step==='WITCH') return role==='WITCH'?'WITCH_POISON':'';
  if (step!=='ACTIONS') return '';
  return {SEER:'SEER_CHECK',GUARD:'GUARD_TARGET',WOLF:'WOLF_TARGET'}[role] || '';
}
export function canPick(action, target, mine, team) {
  return Boolean(action && target.alive && (target.id!==mine || action==='GUARD_TARGET')
    && !(action==='WOLF_TARGET' && team.includes(target.id)));
}
export function parseChat(reply) {
  const match=/^OK MESSAGE (\d+) (\d+) (\d+) (.*)$/u.exec(reply);
  if (!match) return null;
  const [,seq,round,id,text]=match;
  return {seq,round,id,text};
}
