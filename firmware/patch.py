import pathlib, re, sys

root = pathlib.Path(sys.argv[1])


def edit(rel, pairs):
    p = root / rel
    t = p.read_text(errors="surrogateescape")
    for old, new in pairs:
        if new in t:
            continue
        if old not in t:
            sys.exit("missing in %s: %r" % (rel, old[:60]))
        t = t.replace(old, new, 1)
    p.write_text(t, errors="surrogateescape")
    print("patched", rel)


edit("apps/soundbox/board/br28/board_jl701n_demo/board_jl701n_demo_cfg.h", [
    ("#endif //CONFIG_BOARD_JL701N_DEMO\n",
     "#include \"../../../badge/badge_cfg.h\"\n#endif //CONFIG_BOARD_JL701N_DEMO\n"),
])

edit("Makefile", [
    ("c_SRC_FILES := \\\n",
     "c_SRC_FILES := \\\n\tapps/soundbox/badge/badge_main.c \\\n\tapps/soundbox/badge/badge_lcd.c \\\n"),
    ("\tapps/soundbox/badge/badge_lcd.c \\\n",
     "\tapps/soundbox/badge/badge_lcd.c \\\n\tapps/soundbox/badge/badge_codec.c \\\n"),
])

edit("apps/soundbox/app_main.c", [
    ("void app_main()\n{\n", "void badge_start(void);\nvoid app_main()\n{\n"),
    ("\n    app_task_loop();\n}", "\n    badge_start();\n    app_task_loop();\n}"),
])

edit("apps/soundbox/board/br28/board_jl701n_demo/board_jl701n_demo.c", [
    ("void board_init()\n{\n", "void badge_early(void);\nvoid board_init()\n{\n    badge_early();\n"),
    ("    .iomap              = IO_PORTB_01,", "    .iomap              = IO_PORTB_03,"),
])

edit("apps/common/device/usb/device/task_pc.c", [
    ("static void usb_cdc_wakeup(struct usb_device_t *usb_device)\n",
     "void badge_cdc_wakeup(struct usb_device_t *usb_device);\nstatic void usb_cdc_wakeup(struct usb_device_t *usb_device)\n"),
    ("    cdc_set_wakeup_handler(usb_cdc_wakeup);\n#endif\n\n#if TCFG_USB_CUSTOM_HID_ENABLE",
     "    cdc_set_wakeup_handler(badge_cdc_wakeup);\n#endif\n\n#if TCFG_USB_CUSTOM_HID_ENABLE"),
    ("    msd_set_wakeup_handle(usb_msd_wakeup);\n",
     "    void badge_bulk_wakeup(struct usb_device_t *usb_device);\n    msd_set_wakeup_handle(badge_bulk_wakeup);\n"),
])

edit("apps/common/device/usb/usb_std_class_def.h", [
    ("#define CDC_INTR_EP_IN              5\n", "#define CDC_INTR_EP_IN              3\n"),
    ("#define CDC_INTR_EP_ENABLE          0\n", "#define CDC_INTR_EP_ENABLE          1\n"),
])

edit("apps/common/device/usb/device/msd.c", [
    ("static void msd_endpoint_init(struct usb_device_t *usb_device, u32 itf)\n{\n",
     "extern u8 badge_bulk_in[], badge_bulk_out[];\nvoid badge_usb_single_buffer(const usb_dev id, u32 ep);\nstatic void msd_endpoint_init(struct usb_device_t *usb_device, u32 itf)\n{\n"),
    ("0, msd_handle->ep_out_dmabuffer, MAXP_SIZE_BULKIN);", "0, badge_bulk_in, MAXP_SIZE_BULKIN);"),
    ("1, msd_handle->ep_out_dmabuffer, MAXP_SIZE_BULKOUT);\n    usb_g_set_intr_hander(usb_id, MSD_BULK_EP_OUT, msd_wakeup);\n",
     "1, badge_bulk_out, MAXP_SIZE_BULKOUT);\n    usb_g_set_intr_hander(usb_id, MSD_BULK_EP_OUT, msd_wakeup);\n    badge_usb_single_buffer(usb_id, MSD_BULK_EP_OUT);\n"),
    ("    ptr[2] = *cur_itf_num;\n",
     "    ptr[2] = *cur_itf_num;\n    ptr[5] = 0xff;\n    ptr[6] = 0;\n    ptr[7] = 0;\n"),
])

edit("apps/common/device/usb/device/cdc.c", [
    ("static void cdc_endpoint_init(struct usb_device_t *usb_device, u32 itf)\n{\n",
     "void badge_usb_single_buffer(const usb_dev id, u32 ep);\nstatic void cdc_endpoint_init(struct usb_device_t *usb_device, u32 itf)\n{\n"),
    ("CDC_DATA_EP_OUT | USB_DIR_OUT, cdc_wakeup_handler);\n",
     "CDC_DATA_EP_OUT | USB_DIR_OUT, cdc_wakeup_handler);\n    badge_usb_single_buffer(usb_id, CDC_DATA_EP_OUT);\n"),
])

edit("apps/common/third_party_profile/jieli/trans_data_demo/le_trans_data.c", [
    ('#include "rcsp_bluetooth.h"', '#include "btstack/third_party/common/ble_user.h"'),
    ("#define ATT_LOCAL_MTU_SIZE    (200)", "#define ATT_LOCAL_MTU_SIZE    (512)"),
    ("#define ATT_SEND_CBUF_SIZE        (512)", "#define ATT_SEND_CBUF_SIZE        (2048)"),
    ("#define ADV_INTERVAL_MIN          (160*5)", "#define ADV_INTERVAL_MIN          (160)"),
    ("    {16, 24, 10, 600},//11\n    {12, 28, 10, 600},//3.7\n    {8,  20, 10, 600},\n",
     "    {12, 12, 0, 600},\n    {12, 24, 0, 600},\n    {16, 32, 0, 600},\n"),
    ('    log_info("write_callback, handle= 0x%04x,size = %d\\n", handle, buffer_size);\n\n    switch (handle) {\n\n    case ATT_CHARACTERISTIC_2a00_01',
     '    if (handle != ATT_CHARACTERISTIC_ae01_01_VALUE_HANDLE) {\n        log_info("write_callback, handle= 0x%04x,size = %d\\n", handle, buffer_size);\n    }\n\n    switch (handle) {\n\n    case ATT_CHARACTERISTIC_2a00_01'),
    ("void ble_profile_init(void)\n{\n", "void ble_profile_init(void)\n{\n    ble_vendor_set_default_att_mtu(ATT_LOCAL_MTU_SIZE);\n"),
    ("    /* set_connection_data_phy(CONN_SET_CODED_PHY, CONN_SET_CODED_PHY); */\n}",
     "    set_connection_data_length(251, 2120);\n    set_connection_data_phy(CONN_SET_2M_PHY, CONN_SET_2M_PHY);\n}"),
    ("static void set_connection_data_length(", "s8 badge_ble_rssi(void)\n{\n    return con_handle ? ble_vendor_get_peer_rssi(con_handle) : 0;\n}\n\nstatic void set_connection_data_length("),
    # The phone changes the timing itself right after it connects. Two changes at once silence the link, so ask later.
    ("""static void check_connetion_updata_deal(void)
{
    if (connection_update_enable) {
        if (connection_update_cnt < CONN_PARAM_TABLE_CNT) {
            send_request_connect_parameter(connection_update_cnt);
        }
    }
}
""", """static u16 badge_timing_timer;

static void badge_ask_timing(void *priv)
{
    badge_timing_timer = 0;
    if (con_handle && connection_update_cnt < CONN_PARAM_TABLE_CNT) {
        send_request_connect_parameter(connection_update_cnt);
    }
}

static void check_connetion_updata_deal(void)
{
    if (badge_timing_timer) {
        sys_timeout_del(badge_timing_timer);
    }
    badge_timing_timer = sys_timeout_add(NULL, badge_ask_timing, 3000);
}
"""),
    ("    u16 phy_options = CONN_SET_PHY_OPTIONS_S8;", "    u16 phy_options = CONN_SET_PHY_OPTIONS_NONE;"),
    ("""    case ATT_CHARACTERISTIC_ae01_01_VALUE_HANDLE:
        printf("\\n-ae01_rx(%d):", buffer_size);
        printf_buf(buffer, buffer_size);

        if (app_recieve_callback) {
            app_recieve_callback(0, buffer, buffer_size);
        }
        //收发测试，自动发送收到的数据;for test
        if (app_send_user_data_check(buffer_size)) {
            app_send_user_data(ATT_CHARACTERISTIC_ae02_01_VALUE_HANDLE, buffer, buffer_size, ATT_OP_AUTO_READ_CCC);
        }
""", """    case ATT_CHARACTERISTIC_ae01_01_VALUE_HANDLE:
        if (app_recieve_callback) {
            app_recieve_callback(0, buffer, buffer_size);
        }
"""),
])

edit("apps/soundbox/log_config/lib_btctrler_config.c", [
    ("#else\n\nconst uint64_t config_btctler_le_features = 0;\nconst int config_btctler_le_roles    = (LE_ADV | LE_SLAVE);\n#endif\n",
     "#else\n\nconst uint64_t config_btctler_le_features = LE_DATA_PACKET_LENGTH_EXTENSION | LE_2M_PHY;\nconst int config_btctler_le_roles    = (LE_ADV | LE_SLAVE);\n#endif\n"),
    ("#else\nconst int config_btctler_le_hw_nums = 1;\nconst int config_btctler_le_rx_nums = 5;\nconst int config_btctler_le_acl_packet_length = 27;\n",
     "#else\nconst int config_btctler_le_hw_nums = 1;\nconst int config_btctler_le_rx_nums = 20;\nconst int config_btctler_le_acl_packet_length = 251;\n"),
])

edit("apps/soundbox/task_manager/bt/bt_event_fun.c", [
    ("void bt_wait_phone_connect_control(u8 enable)\n{\n", "void bt_wait_phone_connect_control(u8 enable)\n{\n    enable = 0;\n"),
])

edit("apps/soundbox/common/init.c", [
    ("int main()\n{\n    wdt_close();\n\n    os_init();\n\n    setup_arch();\n",
     "void badge_boot_guard(void);\nvoid badge_boot_arm(void);\nint main()\n{\n    badge_boot_guard();\n\n    os_init();\n\n    setup_arch();\n    badge_boot_arm();\n"),
])

edit("apps/soundbox/board/br28/board_jl701n_demo/board_jl701n_demo_global_build_cfg.h", [
    ("#define CONFIG_FLASH_SIZE                       FLASH_SIZE_2M ",
     "#define CONFIG_FLASH_SIZE                       FLASH_SIZE_8M "),
])

edit("cpu/br28/sdk_ld.c", [
    ("RAM_LIMIT_H     = UPDATA_BEG - 0x1000;", "RAM_LIMIT_H     = 0x192000;"),
])

edit("Makefile", [
    ("LFLAGS := \\\n", "LFLAGS := \\\n\t--plugin-opt=-switch-to-lookup=false \\\n\t--wrap=putbyte \\\n\t--wrap=putchar \\\n\t--wrap=exception_analyze \\\n\t--wrap=p33_soft_reset \\\n\t--wrap=wdt_isr \\\n"),
])
