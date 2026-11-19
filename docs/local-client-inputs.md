# Local client inputs — no new client/audio payload in Git

The 158 newly added raw inputs and 19 newly added audio files were removed from the PR tip, not deleted from the owner's disk. docs/local-client-inputs.json records only names, hashes and sizes. New raw/audio paths are ignored. Legacy already-tracked files remain unchanged; this is not a retrospective repository/licensing cleanup.

Obtain these files only from your own permitted client/conversion inputs. No download is performed. On the current WSL host, the preserved input directory is /home/g14-user1/pr81-pr82-local-client-inputs. It is separate from the primary repository and is not committed.

Run `python3 tools/check_local_client_inputs.py` before full runtime/content validation. Exit 0 means the 19 private runtime audio files match; exit 77 means BLOCKED/missing; exit 1 means invalid inputs. Use `--all` to also check the raw reconversion inputs. This command never downloads or copies data.

To stage a private input set in a new checkout, verify each relative path/hash against the manifest, then copy the files to the same relative paths in that checkout. Do not overwrite an existing file with different contents and do not force-add ignored inputs. Then run FONT=<existing TTF> bash build.sh assets and the content/shop/UI checks. The files remain private/ignored; publication must contain metadata only.

A checkout with no private inputs is suitable for source/unit/synthetic tests, but it does not contain the full 14-map audio set. Full content/audio coverage requires the local inputs. Do not weaken content assertions, claim audio PASS, or silently reuse old assets to hide missing files.

Removing paths from the new PR tip does not erase their earlier commits or GitHub objects. No history rewrite/force-push was performed. The same review does not assert redistribution rights for legacy or converted material.
