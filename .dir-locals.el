; Configure Quake codestyle
((nil
  (indent-tabs-mode . t)
  (c-file-style . "bsd")
  (tab-width . 4)
  (dape-command lldb-dap
                :cwd ".local"
                :program "build/debug/bin/quake.soft"
                compile "make")))
