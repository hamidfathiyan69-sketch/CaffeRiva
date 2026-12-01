import { Component, type ErrorInfo, type ReactNode } from 'react';
import type { DesktopApp } from '../types';
import { AppIcon } from '../visuals';
import { AgentsApp } from './agents';
import { AnalyticsApp, RevenueApp } from './dashboards';
import { HelpdeskApp } from './helpdesk';
import { DeploysApp } from './deploys';
import { TerminalApp } from './terminal';
import { SettingsApp } from './settings';
import { CrashApp } from './crash';
const builtins = {
  analytics: AnalyticsApp,
  agents: AgentsApp,
  revenue: RevenueApp,
  helpdesk: HelpdeskApp,
  deploys: DeploysApp,
  terminal: TerminalApp,
  settings: SettingsApp,
  crash: CrashApp,
};
class AppBoundary extends Component<{ children: ReactNode }, { failed: boolean }> {
  state = { failed: false };
  static getDerivedStateFromError() {
    return { failed: true };
  }
  componentDidCatch(error: Error, info: ErrorInfo) {
    console.error('Desktop app render failed', error, info.componentStack);
  }
  render() {
    return this.state.failed ? (
      <div className="dos-empty">
        <h2>This app couldn’t open.</h2>
        <p>Your other windows are still available.</p>
        <button
          type="button"
          className="dos-primary"
          onClick={() => this.setState({ failed: false })}
        >
          Try again
        </button>
      </div>
    ) : (
      this.props.children
    );
  }
}
export function AppBody({ app }: { app: DesktopApp }) {
  const Builtin = builtins[app.id as keyof typeof builtins];
  return (
    <AppBoundary>
      {app.content !== undefined ? (
        app.content
      ) : Builtin ? (
        <Builtin />
      ) : (
        <div className="dos-empty">
          <AppIcon app={app} size={56} />
          <h2>{app.name}</h2>
          <p>{app.description}</p>
        </div>
      )}
    </AppBoundary>
  );
}
