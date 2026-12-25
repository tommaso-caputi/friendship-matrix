#include "together.h"

static char from[7] = "";   // ultimo tocco ricevuto a cui posso ancora rispondere
static uint32_t fromAt = 0, sentAt = 0;
static bool sent = false;   // il mio ultimo tocco aspetta ancora quello dell'altro

const char *togetherWith() {
  if (from[0] && millis() - fromAt >= TOGETHER_MS) from[0] = 0;
  return from;
}

void togetherSent() {
  sent = !*togetherWith();  // se era gia' una risposta e' tutto fatto
  sentAt = millis();
  from[0] = 0;
}

bool togetherReceived(const char *pid, bool marked) {
  bool both = marked || (sent && millis() - sentAt < TOGETHER_CROSS_MS);
  strlcpy(from, both ? "" : pid, sizeof(from));
  fromAt = millis();
  if (both) sent = false;
  return both;
}
