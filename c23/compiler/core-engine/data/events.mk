# STREAM_ROWS is the verbatim output of the host's event-streams query.
ifneq ($(strip $(STREAM_ROWS)),)
FLAGS += -DEXACT_EVENT_STREAMS=1 -DCORE_ENGINE_APP_MODULES=1 -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1
$(DIR)/core-engine/data/events.o: $(DIR)/event-streams.h
$(DIR)/core-engine/data/events.o: EXTRA_FLAGS += -include $(DIR)/event-streams.h

$(DIR)/event-streams.h: $(STREAM_ROWS) core-engine/data/events.mk force
	@mkdir -p $(@D)
	@set -eu; test -s "$<"; \
	    od -An -v -tx1 "$<" > "$@.bytes"; \
	    awk 'BEGIN {printf "#define EXACT_EVENT_STREAM_ROWS \""} \
	         {for (i = 1; i <= NF; ++i) printf "\\x%s", $$i} END {print "\""}' "$@.bytes" > "$@.new"; \
	    cmp -s "$@.new" "$@" || mv "$@.new" "$@"
endif
