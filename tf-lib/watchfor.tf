;;;; Watchfor highlighting
;; Highlights the names on a world's watchfor list wherever they appear in
;; that world's output: whole words, case ignored.
;;
;; After logging in to a world, this asks for the list ("wf #list") and
;; hides the reply.  Whenever you run "wf #list" (or "watchfor #list")
;; yourself, the list you see replaces the one kept.  A world without
;; watchfor answers "Huh?", which is hidden too.
;;
;; To use it, put "/load watchfor.tf" in your .tfrc (QtFugue loads it
;; itself: Options > Watchfor Names).  To change the look, /set
;; watchfor_attr (default "BCbrightcyan", bold bright cyan); to stop,
;; /set watchfor_enabled=0; then /watchfor_refresh.  "/watchfor_list"
;; shows the highlight kept for the current world.
;;
;; The list arrives as "Currently watching for: Name Name ...", wrapped
;; over more lines; every line after it made only of names belongs to it.

/loaded __TFLIB__/watchfor.tf

/test watchfor_attr := (watchfor_attr =~ "") ? "BCbrightcyan" : watchfor_attr
/test watchfor_enabled := (watchfor_enabled =~ "") ? 1 : watchfor_enabled

;; Each world's names, as "world=Name Name ...;" entries.
/set _wf_store=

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
/def -i -Fp1 -q -hLOGIN -E'watchfor_enabled' watchfor_login = \
    /set _wf_pending=%{_wf_pending} ${world_name}%;\
    /send -w${world_name} wf #list%;\
    /repeat -60 1 /_wf_unpend ${world_name}

;; The names come from the server, so anyone there may have made them up.
;; They go into a /def, where a quote would end the pattern and start a
;; macro's body: take nothing but letters, digits and -_'
/def -i _wf_are_names = \
    /return regmatch("^[-A-Za-z0-9_' ]*$$", {*})

;; The list starts.  Highlight what has arrived so far.
/def -i -Fp999 -q -mregexp -t'^Currently watching for: *(.*)$' watchfor_head = \
    /let _first=%{P1}%;\
    /if (!_wf_are_names(_first)) /return 0%; /endif%;\
    /set _wf_collect=$[world_info("name")]%;\
    /set _wf_names=%{_first}%;\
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

;; Keep the current world's names (_wf_names), and define its highlight.
/def -i _wf_build = \
    /_wf_keep $[world_info("name")]%;\
    /_wf_define $[world_info("name")]

/def -i _wf_keep = \
    /if (regmatch(strcat("(^|;)", {1}, "=[^;]*;"), _wf_store)) \
        /set _wf_store=$[strcat({PL}, {P1}, {PR})]%;\
    /endif%;\
    /set _wf_store=%{_wf_store}%{1}=%{_wf_names};

;; (Re)define world %1's highlight from its names.  (?i) ignores case (tf
;; matches a pattern with capitals exactly); [[:<:]] and [[:>:]] are the
;; start and end of a word.
/def -i _wf_define = \
    /purge -mglob -i watchfor_hl_%{1}%;\
    /if (watchfor_enabled & regmatch(strcat("(^|;)", {1}, "=([^;]*);"), _wf_store)) \
        /let _pat=$[replace(" ", "|", {P2})]%;\
        /if (_pat !~ "" & _wf_are_names(replace("|", " ", _pat))) \
            /def -i -Fp5 -q -w'%{1}' -mregexp -P0%{watchfor_attr} \
                -t"(?i)[[:<:]](%{_pat})[[:>:]]" watchfor_hl_%{1}%;\
        /endif%;\
    /endif

;; Every world's highlight again, after watchfor_attr or watchfor_enabled
;; changed.
/def watchfor_refresh = \
    /let _rest=%{_wf_store}%;\
    /while (regmatch("^([^;=]+)=[^;]*;", _rest)) \
        /let _rest=%{PR}%;\
        /_wf_define %{P1}%;\
    /done

/def watchfor_list = /list -i watchfor_hl_${world_name}
