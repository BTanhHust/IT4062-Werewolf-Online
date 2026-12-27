// The TCP protocol promises one ordered reply per command. Never replay a
// command after a disconnect, especially a vote or a potion.
export class GameError extends Error {}
export class Link {
  constructor(url, onDisconnect) {
    this.pending = [];
    this.socket = new WebSocket(url);
    this.socket.onmessage = ({data}) => {
      if (typeof data !== 'string') return this.socket.close();
      const next = this.pending.shift();
      if (!next) return this.socket.close();
      clearTimeout(next.timer);
      if (data.startsWith('ERR ')) next.reject(new GameError(data.slice(4)));
      else next.resolve(data);
    };
    this.socket.onclose = () => {
      for (const item of this.pending.splice(0)) {
        clearTimeout(item.timer);
        item.reject(new GameError('DISCONNECTED'));
      }
      onDisconnect();
    };
  }
  command(line) {
    if (this.socket.readyState !== 1) return Promise.reject(new GameError('DISCONNECTED'));
    if (/[\x00-\x08\x0a-\x1f\x7f]/.test(line) || new TextEncoder().encode(line).length > 1024)
      return Promise.reject(new GameError('INVALID_ARGUMENTS'));
    return new Promise((resolve,reject) => {
      const timer = setTimeout(() => this.socket.close(), 15000);
      this.pending.push({resolve,reject,timer});
      this.socket.send(line);
    });
  }
}
