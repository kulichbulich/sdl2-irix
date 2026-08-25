#!/bin/sh
#
# Generate include/SDL_revision.h with the current source revision, if this
# tree is a git checkout. Outside a git checkout (e.g. this vendored/exported
# tree, which has no .git directory), leave the checked-in
# include/SDL_revision.h untouched -- that is a valid, already-committed
# placeholder, so this is a safe no-op rather than an error.

cd "$(dirname "$0")/.." || exit 1

srcdir=$(pwd)
header="$srcdir/include/SDL_revision.h"

if command -v git >/dev/null 2>&1 && git -C "$srcdir" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    rev=$(git -C "$srcdir" describe --long --always --tags 2>/dev/null)
    if [ -n "$rev" ]; then
        tmp="$header.new"
        {
            echo "#define SDL_REVISION \"$rev\""
            echo "#define SDL_REVISION_NUMBER 0"
        } >"$tmp"
        if [ -f "$header" ] && cmp -s "$tmp" "$header"; then
            rm -f "$tmp"
        else
            mv -f "$tmp" "$header"
        fi
        exit 0
    fi
fi

# Not a git checkout (or git unavailable): keep the existing header as-is.
test -f "$header" || {
    echo "#define SDL_REVISION \"unknown-0:0000000000000000000000000000000000000000\"" >"$header"
    echo "#define SDL_REVISION_NUMBER 0" >>"$header"
}
exit 0
