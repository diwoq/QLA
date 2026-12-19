#!/usr/bin/env bash
set -euo pipefail

tag=$1
# Fetch all pages before matching so an API failure never means "available".
tags=$(gh api --paginate "repos/$GITHUB_REPOSITORY/releases?per_page=100" --jq '.[].tag_name')
if grep -Fxq -- "$tag" <<< "$tags"; then
  echo "Release or draft $tag already exists. Skipping."
  echo "release=false" >> "$GITHUB_OUTPUT"
else
  echo "release=true" >> "$GITHUB_OUTPUT"
fi