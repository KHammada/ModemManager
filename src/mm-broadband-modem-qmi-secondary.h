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

/*
 * Modem object for the second SIM of a dual SIM dual standby QMI modem. It
 * shares the device with the object of the first SIM, which stays in charge of
 * everything that isn't per subscription: radio power, modes, bands, data and
 * SIM slots. This one only does registration, SMS, calls and USSD through
 * clients bound to the second subscription.
 */

#ifndef MM_BROADBAND_MODEM_QMI_SECONDARY_H
#define MM_BROADBAND_MODEM_QMI_SECONDARY_H

#include "mm-broadband-modem-qmi.h"

#define MM_TYPE_BROADBAND_MODEM_QMI_SECONDARY   (mm_broadband_modem_qmi_secondary_get_type ())
#define MM_IS_BROADBAND_MODEM_QMI_SECONDARY(obj) (G_TYPE_CHECK_INSTANCE_TYPE ((obj), MM_TYPE_BROADBAND_MODEM_QMI_SECONDARY))

typedef struct {
    MMBroadbandModemQmi parent;
} MMBroadbandModemQmiSecondary;

typedef struct {
    MMBroadbandModemQmiClass parent;
} MMBroadbandModemQmiSecondaryClass;

GType mm_broadband_modem_qmi_secondary_get_type (void);

/* Looks for a second SIM behind the already initialized @primary modem. If there
 * is one, creates its modem object, to be initialized by the caller, and binds
 * the clients of @primary to the first subscription. */
void         mm_broadband_modem_qmi_secondary_new        (MMBaseModem          *primary,
                                                          GCancellable         *cancellable,
                                                          GAsyncReadyCallback   callback,
                                                          gpointer              user_data);
/* NULL without error if there is no second SIM */
MMBaseModem *mm_broadband_modem_qmi_secondary_new_finish (GAsyncResult         *res,
                                                          GError              **error);

#endif /* MM_BROADBAND_MODEM_QMI_SECONDARY_H */
