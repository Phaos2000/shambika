set -euo pipefail
repo=Phaos2000/shambika
tag=v0.2.5-alpha
id=477005220
source=09c641fff6ba2f1110c7fffe41658ea367508643
test "$GITHUB_REPOSITORY" = "$repo"
test "$GITHUB_REF" = refs/heads/relay-shambika-025-latest-notes-20261210
test "$GITHUB_RUN_ATTEMPT" = 1
test "$(gh api "repos/$repo/git/ref/tags/$tag" --jq .object.sha)" = "$source"
gh api "repos/$repo/releases/$id" > "$RUNNER_TEMP/before.json"
jq -e --arg tag "$tag" '.draft == false and .prerelease == true and .tag_name == $tag and .name == "Shambika 0.2.5 alpha" and (.assets | length == 4)' "$RUNNER_TEMP/before.json" >/dev/null
test "$(jq -jr .body "$RUNNER_TEMP/before.json" | sha256sum | cut -d ' ' -f1)" = 463adadd5fae58ccb30a7d3de1ae91b97c5eebf0e84a7fe7b898779282aee0a2
jq -n --rawfile body .github/shambika-025-latest-notes.md '{body:$body,prerelease:false,make_latest:"true"}' > "$RUNNER_TEMP/update.json"
gh api --method PATCH "repos/$repo/releases/$id" --input "$RUNNER_TEMP/update.json" > "$RUNNER_TEMP/after.json"
jq -e --arg tag "$tag" '.draft == false and .prerelease == false and .tag_name == $tag and .name == "Shambika 0.2.5 alpha"' "$RUNNER_TEMP/after.json" >/dev/null
diff <(jq -c '.assets | map({id,name,size,digest}) | sort_by(.id)' "$RUNNER_TEMP/before.json") <(jq -c '.assets | map({id,name,size,digest}) | sort_by(.id)' "$RUNNER_TEMP/after.json")
test "$(gh api "repos/$repo/git/ref/tags/$tag" --jq .object.sha)" = "$source"
for i in 1 2 3 4 5; do
  latest=$(gh api "repos/$repo/releases/latest" --jq .id)
  if test "$latest" = "$id"; then echo "Verified latest release $tag: unchanged tag and four downloads."; exit 0; fi
  sleep 2
done
exit 1
