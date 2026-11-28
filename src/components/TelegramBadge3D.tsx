import * as React from "react"
import { cn } from "@/lib/utils"

export interface TelegramBadge3DProps extends React.ComponentPropsWithoutRef<"a"> {
  showHandle?: boolean
}

export function TelegramBadge3D({ showHandle = false, className, ...props }: TelegramBadge3DProps) {
  return (
    <a
      href="https://t.me/NuLimit"
      target="_blank"
      rel="noopener noreferrer"
      title="NuLimit on Telegram — https://t.me/NuLimit"
      aria-label="Open NuLimit Telegram channel (https://t.me/NuLimit)"
      className={cn(
        "group/tg inline-flex items-center gap-2 rounded-xl focus-visible:ring-2 focus-visible:ring-sky-400/60 focus-visible:outline-none",
        className
      )}
      {...props}
    >
      <span className="tg-3d-badge">
        <svg
          viewBox="0 0 24 24"
          className="relative z-10 size-[18px] drop-shadow-[0_2px_2px_rgba(3,55,95,0.55)]"
          fill="none"
          aria-hidden="true"
        >
          {/* Deepest 3D under-wing fold */}
          <path
            d="M9.4 14.3L9.1 18.6C9.55 18.6 9.75 18.4 10 18.15L12.15 16.1L9.4 14.3Z"
            fill="#7DD3FC"
          />
          {/* Shaded inner crease */}
          <path
            d="M8.15 13.15L9.1 18.6L9.45 14.35L17.95 6.65L8.15 13.15Z"
            fill="#BAE6FD"
          />
          {/* Raised lit top paper plane facets */}
          <path
            d="M20.35 4.45L3.35 11.0C2.2 11.45 2.21 12.1 3.14 12.38L7.5 13.74L17.6 7.36C18.08 7.07 18.52 7.23 18.16 7.55L9.98 14.93L16.32 19.62C17.17 20.1 17.8 19.85 18.01 18.85L21.08 5.4C21.38 4.2 20.62 3.85 20.35 4.45Z"
            fill="url(#tgPlaneLit)"
          />
          <defs>
            <linearGradient id="tgPlaneLit" x1="3" y1="4" x2="20" y2="19.5" gradientUnits="userSpaceOnUse">
              <stop offset="0%" stopColor="#FFFFFF" />
              <stop offset="65%" stopColor="#F0F9FF" />
              <stop offset="100%" stopColor="#E0F2FE" />
            </linearGradient>
          </defs>
        </svg>
      </span>
      {showHandle && (
        <span className="hidden font-mono text-[11px] text-sky-300/80 transition-colors group-hover/tg:text-sky-200 sm:inline">
          @NuLimit
        </span>
      )}
    </a>
  )
}
