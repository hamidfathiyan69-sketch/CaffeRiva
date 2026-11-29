import { useState } from 'react';
import { Check, Sparkles } from 'lucide-react';
import { Card } from './shared';
import { useTimers } from '../hooks';
import { useDesktop } from '../context';
const TICKETS = [
  {
    id: 4182,
    who: 'Priya N.',
    subject: 'SSO login loops back to the sign-in page',
    priority: 'Urgent',
    status: 'Open',
    time: '4m',
    body: 'Every time I sign in with Google it bounces me back to the login page. Tried two browsers. Whole team is blocked.',
  },
  {
    id: 4181,
    who: 'Daniel K.',
    subject: 'Can we export invoices as CSV?',
    priority: 'Low',
    status: 'Open',
    time: '22m',
    body: 'We need to import our invoices into our accounting software. Is there a way to export them as CSV?',
  },
  {
    id: 4179,
    who: 'Ana R.',
    subject: 'Webhook retries are firing twice',
    priority: 'High',
    status: 'Open',
    time: '1h',
    body: 'Our endpoint is receiving duplicate retry events. Can you check the webhook delivery logs?',
  },
  {
    id: 4176,
    who: 'Tomás B.',
    subject: 'Seat count wrong after downgrade',
    priority: 'High',
    status: 'Pending',
    time: '3h',
    body: 'We downgraded to five seats but the dashboard still shows ten. Can you help?',
  },
  {
    id: 4170,
    who: 'Mei L.',
    subject: 'Love the new dashboard!',
    priority: 'Low',
    status: 'Solved',
    time: '1d',
    body: 'Just a quick thank you. The new dashboard makes our weekly reporting so much easier!',
  },
];
export function HelpdeskApp() {
  const [tickets, setTickets] = useState(TICKETS);
  const [tab, setTab] = useState('Open');
  const [selected, setSelected] = useState(4182);
  const [draft, setDraft] = useState('');
  const [typing, setTyping] = useState(false);
  const { later, clear } = useTimers();
  const { notify } = useDesktop();
  const ticket = tickets.find((t) => t.id === selected);
  function select(id: number) {
    clear();
    setTyping(false);
    setSelected(id);
    setDraft('');
  }
  function changeTab(value: string) {
    setTab(value);
    select(tickets.find((t) => t.status === value)?.id ?? 0);
  }
  function generate() {
    if (!ticket) return;
    const full = `Hi ${ticket.who.split(' ')[0]}, thanks for reaching out about “${ticket.subject}”. We’re reviewing the details with our team and will follow up shortly with the next steps. Thanks for your patience!`;
    clear();
    setTyping(true);
    setDraft('');
    let index = 0;
    function stream() {
      index += 4;
      setDraft(full.slice(0, index));
      if (index < full.length) later(stream, 16);
      else setTyping(false);
    }
    later(stream, 250);
  }
  return (
    <div className="dos-helpdesk">
      <aside>
        <nav>
          {['Open', 'Pending', 'Solved'].map((value) => (
            <button
              type="button"
              key={value}
              aria-pressed={tab === value}
              onClick={() => changeTab(value)}
            >
              {value} <span>{tickets.filter((t) => t.status === value).length}</span>
            </button>
          ))}
        </nav>
        <div className="dos-ticket-list">
          {tickets
            .filter((t) => t.status === tab)
            .map((t) => (
              <button
                type="button"
                key={t.id}
                className={selected === t.id ? 'is-active' : ''}
                onClick={() => select(t.id)}
              >
                <small>
                  #{t.id} · {t.who}
                  <span>{t.time}</span>
                </small>
                <strong>{t.subject}</strong>
                <b data-priority={t.priority}>{t.priority}</b>
              </button>
            ))}
        </div>
      </aside>
      <section>
        {ticket ? (
          <>
            <small>
              #{ticket.id} · {ticket.who}
            </small>
            <h2>{ticket.subject}</h2>
            <Card>{ticket.body}</Card>
            <form
              onSubmit={(e) => {
                e.preventDefault();
                if (!draft.trim() || typing) return;
                setTickets((ts) =>
                  ts.map((t) => (t.id === selected ? { ...t, status: 'Solved' } : t)),
                );
                setDraft('');
                notify({
                  title: 'Demo reply saved',
                  body: `Ticket #${selected} marked solved locally. No email was sent.`,
                  app: 'helpdesk',
                });
              }}
            >
              <textarea
                aria-label="Reply to ticket"
                rows={4}
                maxLength={6000}
                placeholder="Write a reply…"
                value={draft}
                onChange={(e) => setDraft(e.target.value)}
              />
              <footer>
                <button type="button" disabled={typing} onClick={generate}>
                  <Sparkles size={13} />
                  {typing ? 'Drafting…' : 'Draft with AI'}
                </button>
                <button className="dos-primary" type="submit" disabled={!draft.trim() || typing}>
                  <Check size={12} />
                  Save reply
                </button>
              </footer>
            </form>
            <p className="dos-fine-print">Demo inbox · replies are saved for this session only</p>
          </>
        ) : (
          <p className="dos-empty">No tickets in this view.</p>
        )}
      </section>
    </div>
  );
}
