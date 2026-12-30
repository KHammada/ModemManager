/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details:
 */

#include <config.h>

#include <ModemManager.h>
#define _LIBMM_INSIDE_MM
#include <libmm-glib.h>

#include "mm-log-object.h"
#include "mm-iface-modem.h"
#include "mm-iface-modem-3gpp.h"
#include "mm-iface-modem-3gpp-profile-manager.h"
#include "mm-iface-modem-cell-broadcast.h"
#include "mm-iface-modem-firmware.h"
#include "mm-iface-modem-location.h"
#include "mm-iface-modem-messaging.h"
#include "mm-iface-modem-oma.h"
#include "mm-iface-modem-sar.h"
#include "mm-iface-modem-time.h"
#include "mm-broadband-modem-qmi-secondary.h"

static void iface_modem_init                      (MMIfaceModemInterface                   *iface);
static void iface_modem_3gpp_init                 (MMIfaceModem3gppInterface               *iface);
static void iface_modem_3gpp_profile_manager_init (MMIfaceModem3gppProfileManagerInterface *iface);
static void iface_modem_cell_broadcast_init       (MMIfaceModemCellBroadcastInterface      *iface);
static void iface_modem_messaging_init            (MMIfaceModemMessagingInterface          *iface);
static void iface_modem_location_init             (MMIfaceModemLocationInterface           *iface);
static void iface_modem_time_init                 (MMIfaceModemTimeInterface               *iface);
static void iface_modem_sar_init                  (MMIfaceModemSarInterface                *iface);
static void iface_modem_oma_init                  (MMIfaceModemOmaInterface                *iface);
static void iface_modem_firmware_init             (MMIfaceModemFirmwareInterface           *iface);

static MMIfaceModemInterface *iface_modem_parent;

G_DEFINE_TYPE_EXTENDED (MMBroadbandModemQmiSecondary, mm_broadband_modem_qmi_secondary, MM_TYPE_BROADBAND_MODEM_QMI, 0,
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM, iface_modem_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_3GPP, iface_modem_3gpp_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_3GPP_PROFILE_MANAGER, iface_modem_3gpp_profile_manager_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_CELL_BROADCAST, iface_modem_cell_broadcast_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_MESSAGING, iface_modem_messaging_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_LOCATION, iface_modem_location_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_TIME, iface_modem_time_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_SAR, iface_modem_sar_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_OMA, iface_modem_oma_init)
                        G_IMPLEMENT_INTERFACE (MM_TYPE_IFACE_MODEM_FIRMWARE, iface_modem_firmware_init))

/*****************************************************************************/
/* Operations the second SIM must not run */

static void
return_unsupported (gpointer             self,
                    GAsyncReadyCallback  callback,
                    gpointer             user_data)
{
    g_task_report_new_error (self, callback, user_data, return_unsupported,
                             MM_CORE_ERROR, MM_CORE_ERROR_UNSUPPORTED,
                             "Only supported by the modem object of the first SIM");
}

static void
power_up (MMIfaceModem        *self,
          GAsyncReadyCallback  callback,
          gpointer             user_data)
{
    /* Only called when the radio isn't already on */
    return_unsupported (self, callback, user_data);
}

static void
create_bearer (MMIfaceModem        *self,
               MMBearerProperties  *properties,
               GAsyncReadyCallback  callback,
               gpointer             user_data)
{
    return_unsupported (self, callback, user_data);
}

static MMBaseBearer *
create_bearer_finish (MMIfaceModem  *self,
                      GAsyncResult  *res,
                      GError       **error)
{
    return g_task_propagate_pointer (G_TASK (res), error);
}

static void
register_in_network (MMIfaceModem3gpp    *self,
                     const gchar         *operator_id,
                     GCancellable        *cancellable,
                     GAsyncReadyCallback  callback,
                     gpointer             user_data)
{
    return_unsupported (self, callback, user_data);
}

static gboolean
boolean_finish (gpointer       self,
                GAsyncResult  *res,
                GError       **error)
{
    return g_task_propagate_boolean (G_TASK (res), error);
}

/* Interfaces that aren't per subscription are not exported */
static void
check_support (gpointer             self,
               GAsyncReadyCallback  callback,
               gpointer             user_data)
{
    GTask *task;

    task = g_task_new (self, NULL, callback, user_data);
    g_task_return_boolean (task, FALSE);
    g_object_unref (task);
}

/*****************************************************************************/
/* Device identifier */

static void
load_device_identifier (MMIfaceModem        *self,
                        GAsyncReadyCallback  callback,
                        gpointer             user_data)
{
    GTask  *task;
    gchar  *device_identifier;
    GError *error = NULL;

    task = g_task_new (self, NULL, callback, user_data);

    /* Same hardware as the first object, so add something of our own */
    device_identifier = mm_broadband_modem_create_device_identifier (MM_BROADBAND_MODEM (self),
                                                                     "sim2", "", &error);
    if (!device_identifier)
        g_task_return_error (task, error);
    else
        g_task_return_pointer (task, device_identifier, g_free);
    g_object_unref (task);
}

/*****************************************************************************/
/* Create SIM */

static void
create_sim (MMIfaceModem        *self,
            GAsyncReadyCallback  callback,
            gpointer             user_data)
{
    g_autoptr(MmGdbusModemSkeleton) skeleton = NULL;
    g_autofree gchar               *port = NULL;
    MMModemPortInfo                 info = { 0 };

    /* Lets clients tell which SIM this object is */
    g_object_get (self,
                  MM_IFACE_MODEM_DBUS_SKELETON, &skeleton,
                  NULL);
    mm_gdbus_modem_set_primary_sim_slot (MM_GDBUS_MODEM (skeleton), 2);
    /* NetworkManager identifies a modem by its primary port name, and drops
     * other devices named like any of its ports: publish no name of the first
     * modem's */
    port = g_strdup_printf ("%s-sim2", mm_gdbus_modem_get_primary_port (MM_GDBUS_MODEM (skeleton)));
    mm_gdbus_modem_set_primary_port (MM_GDBUS_MODEM (skeleton), port);
    info.name = port;
    info.type = MM_MODEM_PORT_TYPE_QMI;
    mm_gdbus_modem_set_ports (MM_GDBUS_MODEM (skeleton), mm_common_ports_array_to_variant (&info, 1));

    iface_modem_parent->create_sim (self, callback, user_data);
}

/*****************************************************************************/
/* Messaging storages */

static void
load_supported_storages (MMIfaceModemMessaging *self,
                         GAsyncReadyCallback    callback,
                         gpointer               user_data)
{
    GTask *task;

    task = g_task_new (self, NULL, callback, user_data);
    g_task_return_boolean (task, TRUE);
    g_object_unref (task);
}

static gboolean
load_supported_storages_finish (MMIfaceModemMessaging  *self,
                                GAsyncResult           *res,
                                GArray                **mem1,
                                GArray                **mem2,
                                GArray                **mem3,
                                GError                **error)
{
    MMSmsStorage storage = MM_SMS_STORAGE_SM;

    if (!g_task_propagate_boolean (G_TASK (res), error))
        return FALSE;

    /* Only the SIM: the modem storage is shared with the first object, which
     * would list the same messages twice */
    *mem1 = g_array_sized_new (FALSE, FALSE, sizeof (MMSmsStorage), 1);
    g_array_append_val (*mem1, storage);
    *mem2 = g_array_ref (*mem1);
    *mem3 = g_array_ref (*mem1);
    return TRUE;
}

/*****************************************************************************/
/* Creation */

typedef struct {
    MMBaseModem *primary;
} NewContext;

static void
new_context_free (NewContext *ctx)
{
    g_object_unref (ctx->primary);
    g_slice_free (NewContext, ctx);
}

MMBaseModem *
mm_broadband_modem_qmi_secondary_new_finish (GAsyncResult  *res,
                                             GError       **error)
{
    return g_task_propagate_pointer (G_TASK (res), error);
}

static MMBaseModem *
create_modem (MMBaseModem  *primary,
              MMPortQmi    *primary_port,
              GError      **error)
{
    g_autoptr(MMBaseModem)  modem = NULL;
    g_autoptr(GList)        ports = NULL;
    MMPortQmi              *port;

    modem = MM_BASE_MODEM (g_object_new (MM_TYPE_BROADBAND_MODEM_QMI_SECONDARY,
                                         MM_BASE_MODEM_DEVICE,     mm_base_modem_get_device (primary),
                                         MM_BASE_MODEM_PHYSDEV,    mm_base_modem_get_physdev (primary),
                                         MM_BASE_MODEM_DRIVERS,    mm_base_modem_get_drivers (primary),
                                         MM_BASE_MODEM_PLUGIN,     mm_base_modem_get_plugin (primary),
                                         MM_BASE_MODEM_VENDOR_ID,  mm_base_modem_get_vendor_id (primary),
                                         MM_BASE_MODEM_PRODUCT_ID, mm_base_modem_get_product_id (primary),
                                         /* Data stays with the first SIM */
                                         MM_BASE_MODEM_DATA_NET_SUPPORTED, FALSE,
                                         MM_BASE_MODEM_DATA_TTY_SUPPORTED, FALSE,
                                         MM_IFACE_MODEM_SIM_HOT_SWAP_SUPPORTED, FALSE,
                                         NULL));

    /* A second port object on the same device, with clients of its own */
    if (!mm_base_modem_grab_port (modem,
                                  mm_port_peek_kernel_device (MM_PORT (primary_port)),
                                  MM_PORT_GROUP_USED,
                                  MM_PORT_TYPE_QMI,
                                  MM_PORT_SERIAL_AT_FLAG_NONE,
                                  error) ||
        !mm_base_modem_organize_ports (modem, error))
        return NULL;

    port = mm_broadband_modem_qmi_peek_port_qmi (MM_BROADBAND_MODEM_QMI (modem));
    mm_port_qmi_set_subscription (port, MM_PORT_QMI_SUBSCRIPTION_SECONDARY);
    mm_port_qmi_set_subscription (primary_port, MM_PORT_QMI_SUBSCRIPTION_PRIMARY);

    return g_steal_pointer (&modem);
}

static void
get_card_status_ready (QmiClientUim *client,
                       GAsyncResult *res,
                       GTask        *task)
{
    g_autoptr(QmiMessageUimGetCardStatusOutput)  output = NULL;
    NewContext                                  *ctx;
    MMPortQmi                                   *port;
    MMBaseModem                                 *modem;
    GArray                                      *cards = NULL;
    guint16                                      index_gw_secondary = 0xFFFF;
    GError                                      *error = NULL;

    ctx = g_task_get_task_data (task);

    output = qmi_client_uim_get_card_status_finish (client, res, &error);
    if (!output || !qmi_message_uim_get_card_status_output_get_result (output, &error)) {
        g_task_return_error (task, error);
        g_object_unref (task);
        return;
    }

    /* A second SIM means an active secondary GW session on the card in slot 2;
     * the high byte of the session index is the card */
    if (!qmi_message_uim_get_card_status_output_get_card_status (output,
                                                                 NULL, NULL,
                                                                 &index_gw_secondary,
                                                                 NULL,
                                                                 &cards,
                                                                 NULL) ||
        (index_gw_secondary >> 8) != 1 ||
        cards->len < 2 ||
        g_array_index (cards, QmiMessageUimGetCardStatusOutputCardStatusCardsElement, 1).card_state != QMI_UIM_CARD_STATE_PRESENT) {
        g_task_return_pointer (task, NULL, NULL);
        g_object_unref (task);
        return;
    }

    port = mm_broadband_modem_qmi_peek_port_qmi (MM_BROADBAND_MODEM_QMI (ctx->primary));
    if (!port) {
        g_task_return_new_error (task, MM_CORE_ERROR, MM_CORE_ERROR_FAILED, "QMI port is gone");
        g_object_unref (task);
        return;
    }

    modem = create_modem (ctx->primary, port, &error);
    if (!modem)
        g_task_return_error (task, error);
    else
        g_task_return_pointer (task, modem, g_object_unref);
    g_object_unref (task);
}

void
mm_broadband_modem_qmi_secondary_new (MMBaseModem         *primary,
                                      GCancellable        *cancellable,
                                      GAsyncReadyCallback  callback,
                                      gpointer             user_data)
{
    GTask      *task;
    NewContext *ctx;
    MMPortQmi  *port = NULL;
    QmiClient  *client = NULL;

    task = g_task_new (NULL, cancellable, callback, user_data);
    ctx = g_slice_new0 (NewContext);
    ctx->primary = g_object_ref (primary);
    g_task_set_task_data (task, ctx, (GDestroyNotify) new_context_free);

    /* Only modems on QRTR, where a second port on the same device is free of
     * side effects, and only if the modem isn't disabled by an init failure */
    if (MM_IS_BROADBAND_MODEM_QMI (primary))
        port = mm_broadband_modem_qmi_peek_port_qmi (MM_BROADBAND_MODEM_QMI (primary));
    if (port && mm_port_get_subsys (MM_PORT (port)) == MM_PORT_SUBSYS_QRTR)
        client = mm_port_qmi_peek_client (port, QMI_SERVICE_UIM, MM_PORT_QMI_FLAG_DEFAULT);

    if (!client) {
        g_task_return_pointer (task, NULL, NULL);
        g_object_unref (task);
        return;
    }

    qmi_client_uim_get_card_status (QMI_CLIENT_UIM (client),
                                    NULL,
                                    10,
                                    cancellable,
                                    (GAsyncReadyCallback) get_card_status_ready,
                                    task);
}

/*****************************************************************************/

static void
mm_broadband_modem_qmi_secondary_init (MMBroadbandModemQmiSecondary *self)
{
}

/* Every hook that changes the radio, the SIM slots or the data connection is
 * cleared: those belong to the modem object of the first SIM. */

static void
iface_modem_init (MMIfaceModemInterface *iface)
{
    iface_modem_parent = g_type_interface_peek_parent (iface);

    iface->load_device_identifier = load_device_identifier;
    iface->create_sim = create_sim;

    /* DMS would answer with the number of the first SIM */
    iface->load_own_numbers = NULL;
    iface->load_own_numbers_finish = NULL;

    iface->modem_power_up = power_up;
    iface->modem_power_up_finish = (gpointer) boolean_finish;
    iface->modem_after_power_up = NULL;
    iface->modem_after_power_up_finish = NULL;
    iface->modem_power_down = NULL;
    iface->modem_power_down_finish = NULL;
    iface->modem_power_off = NULL;
    iface->modem_power_off_finish = NULL;
    iface->reset = NULL;
    iface->reset_finish = NULL;
    iface->factory_reset = NULL;
    iface->factory_reset_finish = NULL;
    iface->set_current_capabilities = NULL;
    iface->set_current_capabilities_finish = NULL;
    iface->set_current_modes = NULL;
    iface->set_current_modes_finish = NULL;
    iface->set_current_bands = NULL;
    iface->set_current_bands_finish = NULL;
    iface->load_carrier_config = NULL;
    iface->load_carrier_config_finish = NULL;
    iface->setup_carrier_config = NULL;
    iface->setup_carrier_config_finish = NULL;
    iface->load_sim_slots = NULL;
    iface->load_sim_slots_finish = NULL;
    iface->set_primary_sim_slot = NULL;
    iface->set_primary_sim_slot_finish = NULL;
    iface->setup_sim_hot_swap = NULL;
    iface->setup_sim_hot_swap_finish = NULL;
    iface->check_for_sim_swap = NULL;
    iface->check_for_sim_swap_finish = NULL;
    iface->create_bearer = create_bearer;
    iface->create_bearer_finish = create_bearer_finish;
}

static void
iface_modem_3gpp_init (MMIfaceModem3gppInterface *iface)
{
    iface->register_in_network = register_in_network;
    iface->register_in_network_finish = (gpointer) boolean_finish;
    iface->scan_networks = NULL;
    iface->scan_networks_finish = NULL;
    iface->set_packet_service_state = NULL;
    iface->set_packet_service_state_finish = NULL;
    iface->set_eps_ue_mode_operation = NULL;
    iface->set_eps_ue_mode_operation_finish = NULL;
    iface->load_initial_eps_bearer = NULL;
    iface->load_initial_eps_bearer_finish = NULL;
    iface->load_initial_eps_bearer_settings = NULL;
    iface->load_initial_eps_bearer_settings_finish = NULL;
    iface->set_initial_eps_bearer_settings = NULL;
    iface->set_initial_eps_bearer_settings_finish = NULL;
    iface->load_enabled_facility_locks = NULL;
    iface->load_enabled_facility_locks_finish = NULL;
    iface->disable_facility_lock = NULL;
    iface->disable_facility_lock_finish = NULL;
}

static void
iface_modem_3gpp_profile_manager_init (MMIfaceModem3gppProfileManagerInterface *iface)
{
    iface->check_support = (gpointer) check_support;
    iface->check_support_finish = (gpointer) boolean_finish;
}

static void
iface_modem_cell_broadcast_init (MMIfaceModemCellBroadcastInterface *iface)
{
    iface->check_support = (gpointer) check_support;
    iface->check_support_finish = (gpointer) boolean_finish;
}

static void
iface_modem_messaging_init (MMIfaceModemMessagingInterface *iface)
{
    iface->load_supported_storages = load_supported_storages;
    iface->load_supported_storages_finish = load_supported_storages_finish;
    /* Keep the SMS routes the modem has, they're a setting of the card */
    iface->set_default_storage = NULL;
    iface->set_default_storage_finish = NULL;
}

static void
iface_modem_location_init (MMIfaceModemLocationInterface *iface)
{
    iface->load_capabilities = NULL;
    iface->load_capabilities_finish = NULL;
}

static void
iface_modem_time_init (MMIfaceModemTimeInterface *iface)
{
    iface->check_support = (gpointer) check_support;
    iface->check_support_finish = (gpointer) boolean_finish;
}

static void
iface_modem_sar_init (MMIfaceModemSarInterface *iface)
{
    iface->check_support = (gpointer) check_support;
    iface->check_support_finish = (gpointer) boolean_finish;
}

static void
iface_modem_oma_init (MMIfaceModemOmaInterface *iface)
{
    iface->check_support = (gpointer) check_support;
    iface->check_support_finish = (gpointer) boolean_finish;
}

static void
iface_modem_firmware_init (MMIfaceModemFirmwareInterface *iface)
{
    iface->load_list = NULL;
    iface->load_list_finish = NULL;
    iface->load_current = NULL;
    iface->load_current_finish = NULL;
    iface->change_current = NULL;
    iface->change_current_finish = NULL;
    iface->load_update_settings = NULL;
    iface->load_update_settings_finish = NULL;
}

static void
mm_broadband_modem_qmi_secondary_class_init (MMBroadbandModemQmiSecondaryClass *klass)
{
}
