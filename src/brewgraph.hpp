/*
 * KegMon
 * Copyright (c) 2026 Magnus
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Commercial
 */
#ifndef SRC_BREWGRAPH_HPP_
#define SRC_BREWGRAPH_HPP_

#include <basepush.hpp>
#include <main.hpp>

class BrewGraph {
 protected:
  BasePush* _push;
  // Result of the last request, kept per keg since each keg has its own token.
  struct KegStatus {
    bool hasRun = false;
    uint32_t timestamp = 0;
    bool success = false;
    int httpError = 0;
    String response;
  };
  KegStatus _kegStatus[MAX_SCALES];
  UnitIndex _lastIdx = UnitIndex::U1;

  String getApiUrl(const char* path) const;
  void updateStatus(UnitIndex idx, const String& response);

 public:
  explicit BrewGraph(BasePush* push) : _push(push) {}

  void sendPourInformation(UnitIndex idx, float pourVol, float kegVol,
                           uint32_t eventTimeMs, float temperature = NAN);
  void sendKegInformation(UnitIndex idx, float kegVol,
                          float temperature = NAN);
  bool getBeerInformation(JsonObject& obj, UnitIndex idx);

  // Status of the last request for a specific keg.
  bool hasRun(UnitIndex idx) const { return _kegStatus[idx].hasRun; }
  uint32_t getLastTimeStamp(UnitIndex idx) const {
    return _kegStatus[idx].timestamp;
  }
  bool getLastStatus(UnitIndex idx) const { return _kegStatus[idx].success; }
  int getLastError(UnitIndex idx) const { return _kegStatus[idx].httpError; }
  String getLastResponse(UnitIndex idx) const {
    return _kegStatus[idx].response;
  }

  // Status of the most recent request regardless of keg.
  bool hasRun() const { return _kegStatus[_lastIdx].hasRun; }
  uint32_t getLastTimeStamp() const { return _kegStatus[_lastIdx].timestamp; }
  bool getLastStatus() const { return _kegStatus[_lastIdx].success; }
  int getLastError() const { return _kegStatus[_lastIdx].httpError; }
  String getLastResponse() const { return _kegStatus[_lastIdx].response; }
};

#endif  // SRC_BREWGRAPH_HPP_
