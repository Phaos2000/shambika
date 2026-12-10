set -euo pipefail
REPO=Phaos2000/shambika
SOURCE=09c641fff6ba2f1110c7fffe41658ea367508643
TAG=v0.2.5-alpha
test "$GITHUB_REPOSITORY" = "$REPO"
test "$GITHUB_REF" = refs/heads/relay-release-025-verified-20261210
test "$GITHUB_RUN_ATTEMPT" = 1
test "$(gh api "repos/$REPO/actions/runs/48576846080" --jq .conclusion)" = success
test "$(gh api "repos/$REPO/actions/runs/48577575928" --jq .conclusion)" = success
gh api "repos/$REPO/git/commits/$SOURCE" --jq .tree.sha | grep -Fx 103686d1877e75cbab1981d93a549542d7f443fe
test "$(gh api "repos/$REPO/releases" --paginate --jq '.[] | select(.tag_name == "v0.2.5-alpha") | .id')" = ""
test "$(gh api "repos/$REPO/git/matching-refs/tags/$TAG" --jq '.[] | select(.ref == "refs/tags/v0.2.5-alpha") | .object.sha')" = ""
mkdir -p release-payload
while read -r id outer inner name suffix; do
  gh api "repos/$REPO/actions/artifacts/$id/zip" > "$RUNNER_TEMP/$id.zip"
  printf '%s  %s\n' "$outer" "$RUNNER_TEMP/$id.zip" | sha256sum -c
  python - "$RUNNER_TEMP/$id.zip" "release-payload/$name" "$suffix" <<'PY'
import pathlib, sys, zipfile
archive, out, suffix = sys.argv[1:]
with zipfile.ZipFile(archive) as z:
    entries = [x for x in z.namelist() if "/" not in x and x.endswith(suffix)]
    assert len(entries) == 1, entries
    pathlib.Path(out).write_bytes(z.read(entries[0]))
PY
  printf '%s  %s\n' "$inner" "release-payload/$name" | sha256sum -c
  printf '%s  %s\n' "$inner" "$name" >> "$RUNNER_TEMP/payload.sha256"
done <<'MANIFEST'
16376366141 65ff8c700349a4753473b603cd503de3932d77d5c77e844961da3322be1c5215 eb4c10013ff26c5b7dd54fd88bf180dc77277c6e2039190a90f25b0ce0856dd8 Shambika-0.2.5-Windows-x64.zip .zip
16427718456 9d609c1b348e1f7ea59a88ac2055a9e9c62b90bdadf726e0172ce42147d5b19e b5a815011dbd114a69347bbc6305ec55ff6245828dfc1eca78cfb37370dc9519 Shambika-0.2.5-macOS-universal.zip .zip
16420749507 ef401dc0f7fc9f759845618c878573d85b016baf176464a17d06b4dde11fd527 fd11d315fa35e3d81690f34aef29de129ed9e49c31c1272d7fe19fefc34277b6 Shambika-0.2.5-Linux-x64.tar.gz .tar.gz
16426556510 6464045a6622c914e5f463528b86253b4b34887fb922206f8c09ed383a062818 06ddca91ed6f782fa78da1b753e91f701dfa1c3b089fdaada713a1e6fb6a67e6 Shambika-0.2.5-Linux-arm64.tar.gz .tar.gz
MANIFEST
test -s .github/shambika-025-release-notes.md
gh release create "$TAG" release-payload/* --repo "$REPO" --target "$SOURCE" --title 'Shambika 0.2.5 alpha' --draft --prerelease --notes-file .github/shambika-025-release-notes.md
gh api "repos/$REPO/releases" --paginate --jq '.[] | select(.tag_name == "v0.2.5-alpha")' > "$RUNNER_TEMP/draft.json"
jq -e --arg source "$SOURCE" '.draft and .target_commitish == $source and (.assets|length == 4)' "$RUNNER_TEMP/draft.json" > /dev/null
release_id=$(jq -er '.id' "$RUNNER_TEMP/draft.json")
while read -r hash name; do
  actual=$(jq -er --arg name "$name" '.assets[] | select(.name == $name and .state == "uploaded") | .digest' "$RUNNER_TEMP/draft.json")
  test "$actual" = "sha256:$hash"
done < "$RUNNER_TEMP/payload.sha256"
gh api --method PATCH "repos/$REPO/releases/$release_id" -F draft=false -F prerelease=true -f make_latest=false --jq .html_url
test "$(gh api "repos/$REPO/git/ref/tags/$TAG" --jq .object.sha)" = "$SOURCE"
gh api "repos/$REPO/releases/tags/$TAG" --jq '{url:.html_url,draft:.draft,tag:.tag_name,assets:[.assets[].name]}'
