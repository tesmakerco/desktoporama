-- NEST_SMALL=1: small screens, which the worms get through sooner
local small = os.getenv("NEST_SMALL") == "1"
hl.monitor({ output = "LEFT", mode = small and "960x540@60" or "1920x1080@60", position = "0x0", scale = 1 })
hl.monitor({ output = "RIGHT", mode = small and "800x500@60" or "2560x1600@60", position = "1920x0", scale = small and 1 or 1.6 })
hl.monitor({ output = "WAYLAND-1", disabled = true })
hl.config({
  general = { gaps_in = 0, gaps_out = 0, border_size = 0 },
  animations = { enabled = false },
  decoration = { rounding = 0, blur = { enabled = false } },
  misc = { disable_hyprland_logo = true, disable_splash_rendering = true },
  ecosystem = { no_update_news = true, no_donation_nag = true },
  xwayland = { enabled = false },
})
hl.window_rule({ match = { class = "idlescenes" }, float = true })
