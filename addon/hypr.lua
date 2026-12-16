-- Rinne's keys. The Line loads this file with its bind() as the_line_bind, so Settings > Shortcuts can move them; the
-- description ("Group: what it does") puts them in the cheat sheet and the launcher.
local bind = the_line_bind or function(combo, action, opts) hl.bind(combo, action, opts) end

bind("SUPER+G", hl.dsp.global("the-line:rinneEditor"), { desc = "Rinne: open the editor" })
bind("SUPER+SHIFT+G", hl.dsp.global("the-line:rinneToggle"), { desc = "Rinne: play / pause" })
bind("SUPER+CTRL+G", hl.dsp.global("the-line:rinneWipe"), { desc = "Rinne: wipe the focused screen" })
