# Describe the exact revision and side rows selected for this host.
IOS_OBSERVATION_TABLE ?= scene-images-admission.records
SCENE_FILES += $(IOS_OBSERVATION_TABLE)
$(SCENE_DIR)/generated: $(DIR)/flags
$(DIR)/apple/observation.o: $(SCENE_DIR)/observation.inc
$(SCENE_DIR)/observation.inc: $(SCENE_DIR)/$(IOS_OBSERVATION_TABLE) apple/observation.awk apple/profiles.mk
	awk -f apple/observation.awk $< > $@.tmp && mv $@.tmp $@
