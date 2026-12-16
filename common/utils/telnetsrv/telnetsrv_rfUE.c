/*
 * SPDX-License-Identifier: LicenseRef-CSSL-1.0
 */

/*!
 * \brief telnet functions to control the radio of the nrUE during operation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radio/COMMON/common_lib.h"
#include "common/utils/utils.h"

#define TELNETSERVERCODE
#include "telnetsrv.h"

#define ERROR_MSG_RET(mSG, aRGS...) do { prnt(mSG, ##aRGS); return 1; } while (0)

// provided by the UE executable (executables/nr-ue-ru.c)
extern openair0_device_t *get_openair0_device(int card);

/** @brief parse "VALUE[,CARD]"; CARD defaults to 0 */
static int parse_gain_args(const char *buf, double *value, int *card, telnet_printfunc_t prnt)
{
  *card = 0;
  if (!buf || buf[0] == '\0')
    ERROR_MSG_RET("missing argument: expected GAIN(dB)[,RU_ID]\n");
  int n = sscanf(buf, "%lf,%d", value, card);
  if (n < 1)
    ERROR_MSG_RET("invalid format: expected GAIN(dB)[,RU_ID]\n");
  if (*value <= 0)
    ERROR_MSG_RET("gain must be > 0\n");
  return 0;
}

static openair0_device_t *get_device(int card, telnet_printfunc_t prnt)
{
  openair0_device_t *dev = get_openair0_device(card);
  if (!dev) {
    prnt("no radio device for RU %d\n", card);
    return NULL;
  }
  if (!dev->trx_set_gains_func) {
    prnt("radio device of RU %d cannot set gains\n", card);
    return NULL;
  }
  return dev;
}

/**
 * @brief Apply a TX or RX gain on the device of RU \p card.
 *
 * The driver gets a copy of the configuration in which the other gain is 0, so that it only applies the requested one
 * (see trx_usrp_set_gains()). The stored configuration is updated so that later gain changes (e.g., RX AGC) start from
 * the new value.
 */
static int set_gain(char *buf, telnet_printfunc_t prnt, bool tx)
{
  double value;
  int card;
  if (parse_gain_args(buf, &value, &card, prnt))
    return 1;
  openair0_device_t *dev = get_device(card, prnt);
  if (!dev)
    return 1;

  openair0_config_t *cfg = dev->openair0_cfg;
  openair0_config_t req = *cfg;
  if (tx) {
    req.tx_gain[0] = value;
    req.rx_gain[0] = 0;
  } else {
    req.tx_gain[0] = 0;
    req.rx_gain[0] = value;
  }
  int ret = dev->trx_set_gains_func(dev, &req);
  if (ret != 0)
    ERROR_MSG_RET("device refused %s gain %.1f dB on RU %d (returned %d)\n", tx ? "TX" : "RX", value, card, ret);

  if (tx)
    cfg->tx_gain[0] = value;
  else
    cfg->rx_gain[0] = value;
  prnt("RU %d: %s gain set to %.1f dB\n", card, tx ? "TX" : "RX", value);
  return 0;
}

static int set_tx_gain(char *buf, int debug, telnet_printfunc_t prnt)
{
  UNUSED(debug);
  return set_gain(buf, prnt, true);
}

static int set_rx_gain(char *buf, int debug, telnet_printfunc_t prnt)
{
  UNUSED(debug);
  return set_gain(buf, prnt, false);
}

static int get_gains(char *buf, int debug, telnet_printfunc_t prnt)
{
  UNUSED(debug);
  int card = 0;
  if (buf && buf[0] != '\0')
    card = strtol(buf, NULL, 10);
  openair0_device_t *dev = get_openair0_device(card);
  if (!dev)
    ERROR_MSG_RET("no radio device for RU %d\n", card);
  const openair0_config_t *cfg = dev->openair0_cfg;
  prnt("RU %d: tx_gain %.1f dB, rx_gain %.1f dB, rx_gain_offset %.1f dB\n",
       card,
       cfg->tx_gain[0],
       cfg->rx_gain[0],
       cfg->rx_gain_offset[0]);
  return 0;
}

static telnetshell_cmddef_t rfcmds[] = {
    {"get_gains", "[RU_ID(int,opt)]", get_gains},
    {"set_tx_gain", "GAIN(dB,>0)[,RU_ID(int,opt)]", set_tx_gain},
    {"set_rx_gain", "GAIN(dB,>0)[,RU_ID(int,opt)]", set_rx_gain},
    {"", "", NULL},
};

static telnetshell_vardef_t rfvars[] = {
    {"", 0, 0, NULL},
};

void add_rfUE_cmds(void)
{
  add_telnetcmd("rfUE", rfvars, rfcmds);
}
