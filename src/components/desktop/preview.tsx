import { useEffect, useId, useRef } from 'react';

/** Mirror the DOM, not the React app: no duplicate effects, network calls or state. */
export function WindowPreview({
  source,
  width,
  height,
}: {
  source: HTMLElement | null;
  width: number;
  height: number;
}) {
  const target = useRef<HTMLDivElement>(null);
  const prefix = useId().replace(/:/g, '');
  useEffect(() => {
    const host = target.current;
    if (!source || !host) return;
    let frame = 0;
    function mirror() {
      if (!source || !host) return;
      host.setAttribute('inert', '');
      const clone = source.cloneNode(true) as HTMLElement;
      clone.querySelectorAll('iframe,object,embed,script').forEach((node) => node.remove());
      const ids = new Map<string, string>();
      clone.querySelectorAll('[id]').forEach((node) => {
        const old = node.id;
        node.id = `${prefix}-${old}`;
        ids.set(old, node.id);
      });
      clone.querySelectorAll('*').forEach((node) => {
        for (const attribute of [...node.attributes]) {
          let value = attribute.value;
          ids.forEach((newId, oldId) => {
            value = value.replaceAll(`url(#${oldId})`, `url(#${newId})`);
            if (value === `#${oldId}`) value = `#${newId}`;
          });
          if (value !== attribute.value) node.setAttribute(attribute.name, value);
        }
      });
      Object.assign(clone.style, {
        width: `${width}px`,
        height: `${height}px`,
        overflow: 'hidden',
        borderRadius: '0',
      });
      // Canvas pixels cannot be cloned; callers can provide a static fallback for custom canvas apps.
      host.replaceChildren(clone);
    }
    function schedule() {
      cancelAnimationFrame(frame);
      frame = requestAnimationFrame(mirror);
    }
    mirror();
    const observer = new MutationObserver(schedule);
    observer.observe(source, {
      subtree: true,
      childList: true,
      characterData: true,
      attributes: true,
    });
    source.addEventListener('input', schedule);
    return () => {
      observer.disconnect();
      source.removeEventListener('input', schedule);
      cancelAnimationFrame(frame);
      host.replaceChildren();
    };
  }, [source, width, height, prefix]);
  return (
    <div
      className="dos-preview-canvas"
      aria-hidden="true"
      style={{ height: height * (222 / width) }}
    >
      <div
        ref={target}
        className="dos-preview-clone"
        style={{ width, height, transform: `scale(${222 / width})` }}
      />
    </div>
  );
}
