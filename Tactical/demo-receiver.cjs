// Development-only local adapter fixture. It never controls EmptyEpsilon.
const http = require('node:http');
const port = Number(process.argv[2] || 3737);
http.createServer((req, res) => {
  if (req.method !== 'POST' || req.url !== '/tactical') { res.writeHead(404).end(); return; }
  let body = '';
  req.on('data', chunk => { body += chunk; if (body.length > 65536) req.destroy(); });
  req.on('end', () => {
    try {
      const command = JSON.parse(body);
      if (command.station !== 'tactical' || command.version !== 1) throw Error('schema');
      console.log(JSON.stringify(command));
      res.writeHead(204).end();
    } catch { res.writeHead(400).end(); }
  });
}).listen(port, '127.0.0.1', () => console.log(`LOCAL TEST RECEIVER: http://127.0.0.1:${port}/tactical (no game connection)`));
