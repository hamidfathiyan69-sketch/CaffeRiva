import { useEffect, useRef, useState } from 'react';
import { ArrowUp, ChevronDown } from 'lucide-react';
import { Glyph } from '../visuals';
import { useTimers } from '../hooks';

const AGENTS = [
  { id: 'analyst', name: 'Analyst', sub: 'Reads your metrics', hue: 268 },
  { id: 'support', name: 'Support', sub: 'Drafts customer replies', hue: 34 },
  { id: 'sql', name: 'SQL', sub: 'Queries the warehouse', hue: 164 },
];
type Message = { role: 'user' | 'assistant'; text: string; done: boolean };
const greeting: Message = {
  role: 'assistant',
  text: 'Hi! I’m watching your dashboards. Ask me anything — try “how’s MRR?” or “why did churn drop?”',
  done: true,
};

/** Local fixtures only; no prompts or workspace data leave the browser. */
export function demoReply(question: string, agent = 'analyst'): string {
  if (agent === 'sql' || /sql|query|select/i.test(question))
    return "Here's a query for that:\n- SELECT plan, count(*) FROM accounts\n- WHERE created_at > now() - interval '30 days'\n- GROUP BY plan ORDER BY 2 DESC\nThis is a preview; no database is connected.";
  if (agent === 'support')
    return 'Here’s a draft for your customer:\nThanks for reaching out! I’m looking into this with the team and will follow up with an update shortly.\nReview the details before sending.';
  if (/mrr|revenue|money|sales/i.test(question))
    return 'MRR is $84,230, up 6.2% month over month.\n- Pro plan drove 71% of new revenue\n- Expansion beat churn by $3.1k\n- Two annual renewals land next week\nWant a breakdown by region?';
  if (/churn|cancel/i.test(question))
    return 'Churn was 2.4% last month, down from 3.1%.\n- Most cancellations came from the Starter plan\n- Top reason given: missing SSO\n- Accounts with 3+ seats almost never churn\nI’d prioritise SSO on Starter.';
  if (/deploy|ship|release|build/i.test(question))
    return 'Last deploy went out 18 minutes ago (v2.4.1).\n- Build 38s, tests 212 passed\n- Error rate unchanged at 0.04%\n- p95 latency down 11ms\nSafe to keep shipping.';
  return 'Here’s what I found across your workspace.\n- Traffic is up 12.4% today, led by /pricing\n- 3 urgent tickets are waiting on a reply\n- Conversion sits at 3.84%, a 30-day high\nAsk me about revenue, churn or deploys.';
}
export function AgentsApp() {
  const [agent, setAgent] = useState('analyst');
  const [conversations, setConversations] = useState<Record<string, Message[]>>({
    analyst: [greeting],
  });
  const [input, setInput] = useState('');
  const [busy, setBusy] = useState(false);
  const { later, clear } = useTimers();
  const scrollRef = useRef<HTMLDivElement>(null);
  const messages = conversations[agent] ?? [greeting];
  const active = AGENTS.find((a) => a.id === agent)!;
  useEffect(() => {
    const el = scrollRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [messages]);
  function changeAgent(id: string) {
    clear();
    setBusy(false);
    setAgent(id);
    setInput('');
  }
  function send(text = input) {
    const question = text.trim().slice(0, 4000);
    if (!question || busy) return;
    setInput('');
    setBusy(true);
    const start: Message[] = [
      ...messages,
      { role: 'user', text: question, done: true },
      { role: 'assistant', text: '', done: false },
    ];
    setConversations((c) => ({ ...c, [agent]: start }));
    const words = demoReply(question, agent).split(/(\s+)/);
    let index = 0;
    function stream() {
      index += 3;
      const done = index >= words.length;
      setConversations((c) => ({
        ...c,
        [agent]: [
          ...start.slice(0, -1),
          { role: 'assistant', text: words.slice(0, index).join(''), done },
        ],
      }));
      if (done) setBusy(false);
      else later(stream, 35);
    }
    later(stream, 750);
  }
  return (
    <div className="dos-agents">
      <aside className="dos-agent-sidebar">
        <div className="dos-section-label">Agents</div>
        {AGENTS.map((a) => (
          <button
            type="button"
            key={a.id}
            onClick={() => changeAgent(a.id)}
            className={agent === a.id ? 'is-active' : ''}
          >
            <span
              className="dos-agent-avatar"
              style={{
                background: `linear-gradient(135deg,hsl(${a.hue} 90% 64%),hsl(${a.hue + 30} 80% 46%))`,
              }}
            >
              <Glyph name="spark" size={15} />
            </span>
            <span className="min-w-0">
              <strong>{a.name}</strong>
              <small>{a.sub}</small>
            </span>
          </button>
        ))}
      </aside>
      <section className="dos-agent-main">
        <header>
          <span className="dos-agent-mobile">
            <select
              aria-label="Choose agent"
              value={agent}
              onChange={(e) => changeAgent(e.target.value)}
            >
              {AGENTS.map((a) => (
                <option key={a.id} value={a.id}>
                  {a.name}
                </option>
              ))}
            </select>
            <ChevronDown size={12} />
          </span>
          <strong className="dos-agent-desktop-name">{active.name} agent</strong>
          <span className="dos-online">online</span>
          <span className="dos-demo-label" title="Responses are simulated locally">
            Demo
          </span>
        </header>
        <div
          className="dos-messages"
          ref={scrollRef}
          role="log"
          aria-label={`${active.name} conversation`}
          aria-live="polite"
          aria-busy={busy}
        >
          {messages.map((message, i) => (
            <div key={i} className={`dos-message ${message.role === 'user' ? 'is-user' : ''}`}>
              {!message.text && !message.done ? (
                <span className="dos-thinking">Thinking…</span>
              ) : (
                message.text.split('\n').map((line, j) => (
                  <div className={line.startsWith('- ') ? 'dos-message-bullet' : ''} key={j}>
                    {line.startsWith('- ') ? (
                      <>
                        <i />
                        <span
                          className={/SELECT|WHERE|GROUP/.test(line) ? 'font-mono text-xs' : ''}
                        >
                          {line.slice(2)}
                        </span>
                      </>
                    ) : (
                      line
                    )}
                    {!message.done && j === message.text.split('\n').length - 1 && (
                      <span className="dos-caret" />
                    )}
                  </div>
                ))
              )}
            </div>
          ))}
        </div>
        <div className="dos-suggestions">
          {['How’s MRR?', 'Why did churn drop?', 'Is it safe to deploy?'].map((text) => (
            <button type="button" disabled={busy} key={text} onClick={() => send(text)}>
              {text}
            </button>
          ))}
        </div>
        <form
          className="dos-chat-form"
          onSubmit={(e) => {
            e.preventDefault();
            send();
          }}
        >
          <input
            aria-label={`Message ${active.name}`}
            maxLength={4000}
            placeholder={`Message ${active.name}…`}
            value={input}
            onChange={(e) => setInput(e.target.value)}
            autoComplete="off"
          />
          <button type="submit" aria-label="Send" disabled={busy || !input.trim()}>
            <ArrowUp size={16} />
          </button>
        </form>
      </section>
    </div>
  );
}
