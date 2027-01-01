# The three ways to test ExtendRR (CONTRIBUTING.md has when to use which). All of the work is in source/tools/test.sh.
#   make quick     only what your change touches. BASE=<folder or commit> to compare with something else than Git says
#   make check     all tests that need no Docker. AGAIN=1 runs also those that passed before and are unchanged
#   make player    the full run before a stick, in Docker
.PHONY: help quick check player
help:
	@sed -n 's/^#   //p' Makefile
quick check player:
	@BASE='$(BASE)' AGAIN='$(AGAIN)' sh source/tools/test.sh $@
