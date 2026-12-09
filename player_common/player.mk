# Shared AVR feature flags and guards. Include after the player's definitions.
PLAYER_NETWORK ?= 1
PLAYER_NETWORK_BAUD ?= 115200
PLAYER_NETWORK_SPI_ROWS ?= 1
PLAYER_COMMON_DIR ?= ../player_common
UZENET_CLIENT_DIR ?= ../third_party/uzenet/uzenet-uzebox-client
RAM_LIMIT ?= 4096
STACK_RESERVE ?= 512
FLASH_LIMIT ?= 61440
# These players own their PCM mixer and never use the stock channel ABI.
KERNEL_OPTIONS += -DSOUND_MIXER=0 -DENABLE_MIXER=0 -DNO_CHANNELS=1
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DPLAYER_NETWORK=$(PLAYER_NETWORK)
KERNEL_OPTIONS += -DPLAYER_NETWORK_SPI_ROWS=$(PLAYER_NETWORK_SPI_ROWS)
INCLUDES += -I"$(KERNEL_DIR)" -I"$(PLAYER_COMMON_DIR)"
CFLAGS += -I"$(PLAYER_COMMON_DIR)"
ifeq ($(PLAYER_NETWORK),1)
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=128 -DUART_TX_BUFFER_SIZE=8
CFLAGS += -DPLAYER_NETWORK_BAUD=$(PLAYER_NETWORK_BAUD)UL
INCLUDES += -I"$(UZENET_CLIENT_DIR)"
CFLAGS += -I"$(UZENET_CLIENT_DIR)"
OBJECTS += player_network.o player_network_platform.o unfs_client.o uzenet_boot_client.o
player_network.o: $(PLAYER_COMMON_DIR)/player_network.c
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c $< -o $@
player_network_platform.o: $(PLAYER_COMMON_DIR)/player_network_platform.c
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c $< -o $@
unfs_client.o: $(UZENET_CLIENT_DIR)/unfs_client.c
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c $< -o $@
uzenet_boot_client.o: $(UZENET_CLIENT_DIR)/uzenet_boot_client.c
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c $< -o $@
else
KERNEL_OPTIONS += -DUART=0
endif

# Feature switches must invalidate existing objects without requiring make clean.
.player-build-config: player-config-force
	@printf '%s\n' '$(KERNEL_DIR)|$(KERNEL_OPTIONS)|$(CFLAGS)|$(UZENET_CLIENT_DIR)' > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp
include $(PLAYER_COMMON_DIR)/player_input.mk
$(OBJECTS): .player-build-config
all: check-size check-ram
.PHONY: check-size check-ram player-config-force
player-config-force:
check-size: $(TARGET)
	@used=`avr-size -C --mcu=$(MCU) $(TARGET) | awk '/Program:/ {print $$2}'`; test "$$used" -le "$(FLASH_LIMIT)" || { echo "ERROR: flash $$used > $(FLASH_LIMIT)"; exit 1; }
check-ram: $(TARGET)
	@used=`avr-size -C --mcu=$(MCU) $(TARGET) | awk '/Data:/ {print $$2}'`; lim=`expr $(RAM_LIMIT) - $(STACK_RESERVE)`; test "$$used" -le "$$lim" || { echo "ERROR: static RAM $$used leaves < $(STACK_RESERVE) stack"; exit 1; }

player_pcm_mixer.o: $(PLAYER_COMMON_DIR)/player_pcm_mixer.s $(PLAYER_COMMON_DIR)/player_uart_rx.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)

# Deployment is one padded UZE, including its entire selected data payload.
PLAYER_SPI_BANKS ?= 2
PACK_INFO = $(PROJECT).pack.properties
$(PACK_INFO): $(INFO) player-config-force
	@sed '/^dependency=/d; /^spiram=/d; /^esp8266=/d' $(INFO) > $@.tmp
	@printf 'dependency=%s\nspiram=%s\nesp8266=default\n' '$(PLAYER_PAYLOAD)' '$(PLAYER_SPI_BANKS)' >> $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp
%.uze: $(PROJECT).hex $(PACK_INFO) $(PLAYER_PAYLOAD)
	$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ $(PACK_INFO)
clean: player-clean
.PHONY: player-clean
player-clean:
	-rm -f .player-build-config .player-build-config.tmp $(PACK_INFO) $(PACK_INFO).tmp player_network.o player_network_platform.o unfs_client.o uzenet_boot_client.o player_pcm_mixer.o player_input.o player_keyboard.o
