import { useEffect, useRef, useState } from 'react';
import { useDesktop } from '../context';
export function TerminalApp() {
  const { open, apps, user, settings, setSettings, product } = useDesktop();
  const host = user.name.toLowerCase().replace(/[^a-z0-9]/g, '') || 'user';
  const prompt = `${host}@desk ~ %`;
  const [lines, setLines] = useState([
    "Desktop OS terminal — type 'help' to get started.",
    'Sandboxed demo · no shell commands are executed.',
  ]);
  const [input, setInput] = useState(''),
    [history, setHistory] = useState<string[]>([]),
    [index, setIndex] = useState(-1);
  const inputRef = useRef<HTMLInputElement>(null),
    scrollRef = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const el = scrollRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [lines]);
  function run(command: string) {
    const [cmd, ...args] = command.trim().split(/\s+/);
    let output: string[] = [];
    switch (cmd.toLowerCase()) {
      case '':
        break;
      case 'help':
        output = [
          'apps             list installed apps',
          'open <app>       launch an app',
          'theme <light|dark>',
          'accent <0-360>   change accent hue',
          'neofetch         system info',
          'whoami · date · clear',
        ];
        break;
      case 'apps':
      case 'ls':
        output = apps.map((a) => `${a.id.padEnd(14)}${a.name}`);
        break;
      case 'open': {
        const query = args.join(' ').toLowerCase();
        const app =
          query && apps.find((a) => a.id === query || a.name.toLowerCase().includes(query));
        if (app) {
          open(app.id);
          output = [`launching ${app.name}…`];
        } else output = [`open: no app named '${query}'`];
        break;
      }
      case 'theme':
        if (args[0] === 'light' || args[0] === 'dark') {
          setSettings({ mode: args[0] });
          output = [`theme → ${args[0]}`];
        } else output = ['usage: theme light|dark'];
        break;
      case 'accent': {
        const hue = Number(args[0]);
        if (args[0] && Number.isFinite(hue)) {
          setSettings({ accent: ((hue % 360) + 360) % 360 });
          output = [`accent → ${hue}°`];
        } else output = ['usage: accent <0-360>'];
        break;
      }
      case 'whoami':
        output = [host];
        break;
      case 'date':
        output = [new Date().toString()];
        break;
      case 'neofetch':
        output = [
          `   ▗▄▄▄▄▖     ${host}@desk`,
          '  ▐▛▀▀▀▀▜▌    ───────────',
          `  ▐▌ ▄▄ ▐▌    OS: ${product}`,
          `  ▐▌ ▀▀ ▐▌    Apps: ${apps.length}`,
          `  ▐▙▄▄▄▄▟▌    Accent: ${settings.accent}°`,
          '   ▝▀▀▀▀▘     Shell: sandboxed',
        ];
        break;
      case 'clear':
        setLines([]);
        return;
      default:
        output = [`command not found: ${cmd}`];
    }
    setLines((log) => [...log, `${prompt} ${command}`, ...output].slice(-500));
  }
  return (
    <div className="dos-terminal" ref={scrollRef} onClick={() => inputRef.current?.focus()}>
      {lines.map((line, i) => (
        <div key={i}>
          {line.startsWith(prompt) ? (
            <>
              <span>{prompt}</span>
              {line.slice(prompt.length)}
            </>
          ) : (
            line
          )}
        </div>
      ))}
      <form
        onSubmit={(e) => {
          e.preventDefault();
          run(input);
          if (input.trim()) setHistory((h) => [input, ...h].slice(0, 100));
          setIndex(-1);
          setInput('');
        }}
      >
        <label htmlFor="dos-terminal-command">{prompt} </label>
        <input
          id="dos-terminal-command"
          aria-label="Terminal input"
          ref={inputRef}
          value={input}
          maxLength={1000}
          autoComplete="off"
          spellCheck={false}
          onChange={(e) => setInput(e.target.value)}
          onKeyDown={(e) => {
            if (e.key === 'ArrowUp' && history.length) {
              e.preventDefault();
              const next = Math.min(index + 1, history.length - 1);
              setIndex(next);
              setInput(history[next]);
            }
            if (e.key === 'ArrowDown') {
              e.preventDefault();
              const next = Math.max(-1, index - 1);
              setIndex(next);
              setInput(next >= 0 ? history[next] : '');
            }
          }}
        />
      </form>
    </div>
  );
}
