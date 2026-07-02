.PHONY: help lint

help: ## Show available targets
	@grep -E '^[a-zA-Z_%-]+:.*##' $(MAKEFILE_LIST) | sort | \
		awk 'BEGIN {FS = ":.*## "}; {printf "  \033[36m%-20s\033[0m %s\n", $$1, $$2}'

lint: ## Run bb advisory conventions lint (advisory only — non-gating)
	python3 app/.breadboard/scripts/bbtool.py lint --root app --profile consumer
