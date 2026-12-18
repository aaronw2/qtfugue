;;;; Watchfor highlighting
;; Highlights the names on a world's watchfor list wherever they appear in
;; that world's output: whole words, case ignored.
;;
;; After logging in to a world, this asks for the list ("wf #list") and
;; hides the reply.  Whenever you run "wf #list" (or "watchfor #list")
;; yourself, the list you see replaces the one kept.  A world without
;; watchfor answers "Huh?", which is hidden too.
;;
;; To use it, put "/load watchfor.tf" in your .tfrc.  To change the look,
;; /set watchfor_attr (default "BCbrightcyan", bold bright cyan), then run
;; "wf #list" again.  "/watchfor_list" shows the highlight kept for the
;; current world.
;;
;; The list arrives as "Currently watching for: Name Name ...", wrapped
;; over more lines; every line after it made only of names belongs to it.

/loaded __TFLIB__/watchfor.tf

/test watchfor_attr := (watchfor_attr =~ "") ? "BCbrightcyan" : watchfor_attr

;; Worlds waiting for the reply to the "wf #list" sent at login.
/set _wf_pending=
;; The world whose list is arriving, and the names so far.
/set _wf_collect=
/set _wf_names=

/def -i _wf_is_pending = \
    /return strstr(strcat(" ", _wf_pending, " "), strcat(" ", {1}, " ")) >= 0

/def -i _wf_unpend = \
    /set _wf_pending=$[replace(strcat(" ", {1}, " "), " ", \
        strcat(" ", _wf_pending, " "))]

;; Ask for the list after logging in (after tf's own login hook).
/def -i -Fp1 -q -hLOGIN watchfor_login = \
    /set _wf_pending=%{_wf_pending} ${world_name}%;\
    /send -w${world_name} wf #list%;\
    /repeat -60 1 /_wf_unpend ${world_name}

;; The list starts.  Highlight what has arrived so far.
/def -i -Fp999 -q -mregexp -t'^Currently watching for: *(.*)$' watchfor_head = \
    /set _wf_collect=$[world_info("name")]%;\
    /set _wf_names=%{P1}%;\
    /_wf_build%;\
    /if (_wf_is_pending(world_info("name"))) /substitute -ag %{*}%; /endif

;; While a list arrives: a line of names continues it, anything else ends it.
/def -i -Fp1000 -q -mregexp -t'^' -E'_wf_collect =~ world_info("name")' \
    watchfor_more = \
    /if (regmatch("^[-A-Za-z0-9_']+( [-A-Za-z0-9_']+)*$", {*})) \
        /set _wf_names=%{_wf_names} %{*}%;\
        /_wf_build%;\
        /if (_wf_is_pending(world_info("name"))) /substitute -ag %{*}%; /endif%;\
    /else \
        /set _wf_collect=%;\
        /_wf_unpend $[world_info("name")]%;\
    /endif

;; A world without watchfor.
/def -i -Fp998 -q -mregexp -t'^Huh[?]' \
    -E'_wf_is_pending(world_info("name"))' watchfor_huh = \
    /_wf_unpend $[world_info("name")]%;\
    /substitute -ag %{*}

;; (Re)define the current world's highlight from _wf_names.  (?i) ignores
;; case (tf matches a pattern with capitals exactly); [[:<:]] and [[:>:]]
;; are the start and end of a word.
/def -i _wf_build = \
    /let _w=$[world_info("name")]%;\
    /let _pat=$[replace(" ", "|", _wf_names)]%;\
    /purge -mglob -i watchfor_hl_%{_w}%;\
    /if (_pat !~ "") \
        /def -i -Fp5 -q -w'%{_w}' -mregexp -P0%{watchfor_attr} \
            -t"(?i)[[:<:]](%{_pat})[[:>:]]" watchfor_hl_%{_w}%;\
    /endif

/def watchfor_list = /list -i watchfor_hl_${world_name}
