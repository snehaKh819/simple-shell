const http = require('http');
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');

const PORT = process.env.PORT || 3000;
const READY_MARKER = '__SHELL_READY__';
const WEB_UI_DIR = __dirname;
const PROJECT_ROOT = path.join(__dirname, '..');

const MIME_TYPES = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'application/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8',
    '.png': 'image/png',
    '.jpg': 'image/jpeg',
    '.jpeg': 'image/jpeg',
    '.gif': 'image/gif',
    '.svg': 'image/svg+xml',
    '.ico': 'image/x-icon'
};

class ShellSession {
    constructor(executablePath, cwd) {
        this.executablePath = executablePath;
        this.cwd = cwd;
        this.queue = [];
        this.shell = null;
        this.shellReady = false;
        this.isBusy = false;
        this.stdoutBuffer = '';
        this.stderrBuffer = '';
        this.currentRequest = null;
        this.currentTimeout = null;
        this.startShell();
    }

    startShell() {
        if (this.shell) {
            return;
        }

        this.stdoutBuffer = '';
        this.stderrBuffer = '';
        this.shellReady = false;
        this.isBusy = false;
        this.currentRequest = null;

        this.shell = spawn(this.executablePath, [], {
            cwd: this.cwd,
            stdio: ['pipe', 'pipe', 'pipe']
        });

        this.shell.stdout.setEncoding('utf8');
        this.shell.stderr.setEncoding('utf8');

        this.shell.stdout.on('data', (chunk) => this.handleStdout(chunk));
        this.shell.stderr.on('data', (chunk) => this.handleStderr(chunk));

        this.shell.on('exit', (code, signal) => {
            this.handleShellExit(code, signal);
        });

        this.shell.on('error', (error) => {
            console.error('Shell process error:', error);
            this.restartShell();
        });
    }

    restartShell() {
        if (this.shell) {
            this.shell.stdout.removeAllListeners();
            this.shell.stderr.removeAllListeners();
            this.shell.removeAllListeners();
            this.shell.kill();
            this.shell = null;
        }

        this.shellReady = false;
        this.isBusy = false;
        this.stdoutBuffer = '';
        this.stderrBuffer = '';

        if (this.currentTimeout) {
            clearTimeout(this.currentTimeout);
            this.currentTimeout = null;
        }
        if (this.currentRequest) {
            this.currentRequest.reject({
                error: 'Shell process restarted'
            });
            this.currentRequest = null;
        }

        setTimeout(() => this.startShell(), 250);
    }

    handleShellExit(code, signal) {
        const message = `Shell exited (code: ${code}, signal: ${signal})`;
        console.warn(message);

        if (this.currentRequest) {
            const originalCommand = (this.currentRequest.command || '').trim();
            if (originalCommand === 'exit') {
                this.currentRequest.resolve({
                    stdout: 'Shell session closed.',
                    stderr: '',
                    exitCode: 0
                });
            } else {
                this.currentRequest.reject({
                    error: message,
                    stdout: this.stdoutBuffer,
                    stderr: this.stderrBuffer
                });
            }
            this.currentRequest = null;
        }

        if (this.currentTimeout) {
            clearTimeout(this.currentTimeout);
            this.currentTimeout = null;
        }

        this.shell = null;
        this.shellReady = false;
        this.isBusy = false;
        this.stdoutBuffer = '';
        this.stderrBuffer = '';

        setTimeout(() => this.startShell(), 250);
    }

    handleStdout(chunk) {
        this.stdoutBuffer += chunk;

        if (!this.shellReady) {
            const markerIndex = this.stdoutBuffer.indexOf(READY_MARKER);
            if (markerIndex !== -1) {
                const trailing = this.stdoutBuffer.slice(markerIndex + READY_MARKER.length);
                this.stdoutBuffer = trailing.replace(/^\r?\n/, '');
                this.shellReady = true;
                this.processQueue();
            }
            return;
        }

        if (!this.isBusy || !this.currentRequest) {
            return;
        }

        let markerIndex = this.stdoutBuffer.indexOf(READY_MARKER);
        if (markerIndex === -1) {
            return;
        }

        const commandOutput = this.stdoutBuffer.slice(0, markerIndex);
        let remaining = this.stdoutBuffer.slice(markerIndex + READY_MARKER.length);
        remaining = remaining.replace(/^\r?\n/, '');
        this.stdoutBuffer = remaining;

        if (this.currentTimeout) {
            clearTimeout(this.currentTimeout);
            this.currentTimeout = null;
        }

        let stdoutText = commandOutput.replace(/\r/g, '');
        let exitCode = null;
        const statusMatch = stdoutText.match(/(?:^|\n)__STATUS__:(-?\d+)\s*$/);
        if (statusMatch) {
            exitCode = parseInt(statusMatch[1], 10);
            stdoutText = stdoutText.replace(/(?:^|\n)__STATUS__:(-?\d+)\s*$/, '');
            stdoutText = stdoutText.replace(/\n$/, '');
        }
        if (exitCode === null) {
            exitCode = 0;
        }

        const result = {
            stdout: stdoutText,
            stderr: this.stderrBuffer.replace(/\r/g, ''),
            exitCode: exitCode
        };

        this.currentRequest.resolve(result);
        this.finishRequest();
    }

    handleStderr(chunk) {
        this.stderrBuffer += chunk;
    }

    finishRequest() {
        this.currentRequest = null;
        this.isBusy = false;
        this.stdoutBuffer = '';
        this.stderrBuffer = '';
        this.processQueue();
    }

    processQueue() {
        if (!this.shell || !this.shellReady || this.isBusy) {
            return;
        }

        const next = this.queue.shift();
        if (!next) {
            return;
        }

        this.isBusy = true;
        this.currentRequest = next;
        this.stdoutBuffer = '';
        this.stderrBuffer = '';

        try {
            this.shell.stdin.write(`${next.command}\n`);
        } catch (error) {
            this.isBusy = false;
            this.currentRequest = null;
            next.reject({ error: `Failed to write to shell: ${error.message}` });
            this.processQueue();
            return;
        }

        const timeoutMs = next.timeoutMs || 15000;
        this.currentTimeout = setTimeout(() => {
            if (!this.shell) {
                return;
            }

            this.shell.kill();
            if (this.currentRequest) {
                this.currentRequest.reject({
                    error: `Command timed out after ${timeoutMs} ms`,
                    stdout: this.stdoutBuffer.replace(/\r/g, ''),
                    stderr: this.stderrBuffer.replace(/\r/g, '')
                });
            }
            this.currentRequest = null;
            this.isBusy = false;
            this.stdoutBuffer = '';
            this.stderrBuffer = '';
        }, timeoutMs);
    }

    runCommand(command, options = {}) {
        if (!command || !command.trim()) {
            return Promise.resolve({ stdout: '', stderr: '', exitCode: 0 });
        }

        return new Promise((resolve, reject) => {
            this.queue.push({ command, resolve, reject, timeoutMs: options.timeoutMs });
            this.processQueue();
        });
    }

    sendSignal(signal) {
        if (!this.shell) {
            return { ok: false, message: 'Shell is not running' };
        }

        if (!signal) {
            return { ok: false, message: 'Signal is required' };
        }

        try {
            if (this.shell.pid) {
                try {
                    process.kill(-this.shell.pid, signal);
                    return { ok: true };
                } catch (groupError) {
                    // Fallback to direct signal below
                }
            }

            const sent = this.shell.kill(signal);
            if (!sent) {
                return { ok: false, message: 'Failed to deliver signal' };
            }
            return { ok: true };
        } catch (error) {
            return { ok: false, message: error.message };
        }
    }
}

function findExecutable() {
    const candidates = [];
    if (process.platform === 'win32') {
        candidates.push(path.join(PROJECT_ROOT, 'bin', 'shell.exe'));
    }
    candidates.push(path.join(PROJECT_ROOT, 'bin', 'shell'));
    candidates.push(path.join(PROJECT_ROOT, 'bin', 'shell.exe'));

    for (const candidate of candidates) {
        if (fs.existsSync(candidate)) {
            return candidate;
        }
    }

    throw new Error('Compiled shell executable not found. Please run `make` to build the project.');
}

const shellSession = new ShellSession(findExecutable(), PROJECT_ROOT);

function serveStaticAsset(req, res) {
    let safePath = req.url;
    if (safePath === '/' || safePath === '') {
        safePath = '/index.html';
    }

    const resolved = path.normalize(path.join(WEB_UI_DIR, safePath));
    if (!resolved.startsWith(WEB_UI_DIR)) {
        res.writeHead(403, { 'Content-Type': 'text/plain; charset=utf-8' });
        res.end('Forbidden');
        return;
    }

    fs.readFile(resolved, (err, data) => {
        if (err) {
            res.writeHead(err.code === 'ENOENT' ? 404 : 500, { 'Content-Type': 'text/plain; charset=utf-8' });
            res.end(err.code === 'ENOENT' ? 'Not Found' : 'Internal Server Error');
            return;
        }

        const ext = path.extname(resolved).toLowerCase();
        res.writeHead(200, { 'Content-Type': MIME_TYPES[ext] || 'application/octet-stream' });
        res.end(data);
    });
}

function handleApiCommand(req, res) {
    if (req.method !== 'POST') {
        res.writeHead(405, { 'Content-Type': 'application/json; charset=utf-8', 'Allow': 'POST' });
        res.end(JSON.stringify({ error: 'Method Not Allowed' }));
        return;
    }

    let body = '';
    req.on('data', (chunk) => {
        body += chunk.toString();
        if (body.length > 1_000_000) {
            req.connection.destroy();
        }
    });

    req.on('end', () => {
        let payload;
        try {
            payload = JSON.parse(body || '{}');
        } catch (error) {
            res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: 'Invalid JSON payload' }));
            return;
        }

        const command = (payload.command || '').toString();
        if (!command.trim()) {
            res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: 'Command is required' }));
            return;
        }

        shellSession
            .runCommand(command, { timeoutMs: payload.timeoutMs })
            .then((result) => {
                res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
                res.end(JSON.stringify(result));
            })
            .catch((error) => {
                res.writeHead(500, { 'Content-Type': 'application/json; charset=utf-8' });
                res.end(JSON.stringify(error));
            });
    });
}

function handleApiSignal(req, res) {
    if (req.method !== 'POST') {
        res.writeHead(405, { 'Content-Type': 'application/json; charset=utf-8', 'Allow': 'POST' });
        res.end(JSON.stringify({ error: 'Method Not Allowed' }));
        return;
    }

    let body = '';
    req.on('data', (chunk) => {
        body += chunk.toString();
        if (body.length > 50_000) {
            req.connection.destroy();
        }
    });

    req.on('end', () => {
        let payload;
        try {
            payload = JSON.parse(body || '{}');
        } catch (error) {
            res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: 'Invalid JSON payload' }));
            return;
        }

        const signal = (payload.signal || '').toString();
        if (!signal) {
            res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: 'Signal is required' }));
            return;
        }

        if (!['SIGINT', 'SIGTERM'].includes(signal)) {
            res.writeHead(400, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: 'Unsupported signal' }));
            return;
        }

        const result = shellSession.sendSignal(signal);
        if (result.ok) {
            res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ success: true }));
        } else {
            res.writeHead(500, { 'Content-Type': 'application/json; charset=utf-8' });
            res.end(JSON.stringify({ error: result.message || 'Failed to send signal' }));
        }
    });
}

const server = http.createServer((req, res) => {
    if (req.url.startsWith('/api/command')) {
        handleApiCommand(req, res);
        return;
    }
    if (req.url.startsWith('/api/signal')) {
        handleApiSignal(req, res);
        return;
    }

    serveStaticAsset(req, res);
});

server.listen(PORT, () => {
    console.log(`Shell web server listening on http://localhost:${PORT}`);
});
