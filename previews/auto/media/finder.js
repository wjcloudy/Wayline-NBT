const finder = {
  "live": {
    "now": 67.3,
    "arrival": 62,
    "minutes": -1,
    "target": -1,
    "title": "7.0 mi \u00b7 Test CCS",
    "line": "50 kW \u00b7 62% on arrival \u00b7 3 free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [3 free \u00b7 just now]  Route  \u00b7  7.0 mi  [62% on arrival]  Charge plan  [Duration after routing]  ",
    "actions": [
      "Add stop"
    ],
    "live": true,
    "fits": true
  },
  "busy": {
    "now": 67.3,
    "arrival": 62,
    "minutes": -1,
    "target": -1,
    "title": "7.0 mi \u00b7 Test CCS",
    "line": "50 kW \u00b7 62% on arrival \u00b7 None free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [None free \u00b7 just now]  Route  \u00b7  7.0 mi  [62% on arrival]  Charge plan  [Choose another site]  ",
    "actions": [],
    "live": true,
    "fits": false
  },
  "unknown": {
    "now": 67.3,
    "arrival": 62,
    "minutes": -1,
    "target": -1,
    "title": "7.0 mi \u00b7 Test CCS",
    "line": "50 kW \u00b7 62% on arrival \u00b7 Availability unknown",
    "message": "CCS charging  \u00b7  50 kW  [Availability unknown]  Route  \u00b7  7.0 mi  [62% on arrival]  Charge plan  [Duration after routing]  ",
    "actions": [
      "Add stop"
    ],
    "live": true,
    "fits": true
  },
  "lost": {
    "now": -1,
    "arrival": -1,
    "minutes": -1,
    "target": -1,
    "title": "7.0 mi \u00b7 Test CCS",
    "line": "50 kW \u00b7 3 free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [3 free \u00b7 just now]  Route  \u00b7  7.0 mi  [No verified charge level]  Charge plan  [Route without an energy estimate]  ",
    "actions": [
      "Route here"
    ],
    "live": false,
    "fits": false
  },
  "added": {
    "now": 67.3,
    "arrival": 62,
    "minutes": 0,
    "target": -1,
    "title": "7.0 mi \u00b7 Plan  \u00b7  Test CCS",
    "line": "50 kW \u00b7 62% on arrival \u00b7 No charge needed \u00b7 3 free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [3 free \u00b7 just now]  Route  \u00b7  7.0 mi  [62% on arrival]  On your route  [No charge needed  \u00b7  Removing replans the route]  ",
    "actions": [
      "Remove"
    ],
    "live": true,
    "fits": true
  },
  "low": {
    "now": 25,
    "arrival": 20,
    "minutes": 18,
    "target": 54,
    "title": "7.0 mi \u00b7 Plan  \u00b7  Test CCS",
    "line": "50 kW \u00b7 20% on arrival \u2192 54% \u00b7 3 free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [3 free \u00b7 just now]  Route  \u00b7  7.0 mi  [20% on arrival  \u2192  54% target]  Suggested stop  [18 min charging]  ",
    "actions": [
      "Add stop"
    ],
    "live": true,
    "fits": true
  },
  "topUp": {
    "now": 25,
    "arrival": 20,
    "minutes": 14,
    "target": 45,
    "title": "7.0 mi \u00b7 Plan  \u00b7  Test CCS",
    "line": "50 kW \u00b7 20% on arrival \u2192 45% \u00b7 3 free \u00b7 just now",
    "message": "CCS charging  \u00b7  50 kW  [3 free \u00b7 just now]  Route  \u00b7  7.0 mi  [20% on arrival  \u2192  45% target]  On your route  [14 min charging  \u00b7  Removing replans the route]  ",
    "actions": [
      "Remove"
    ],
    "live": true,
    "fits": true
  },
  "addedUnknown": {
    "now": 67.3,
    "arrival": 62,
    "minutes": 0,
    "target": -1,
    "title": "7.0 mi \u00b7 Plan  \u00b7  Test CCS",
    "line": "50 kW \u00b7 62% on arrival \u00b7 No charge needed \u00b7 Availability unknown",
    "message": "CCS charging  \u00b7  50 kW  [Availability unknown]  Route  \u00b7  7.0 mi  [62% on arrival]  On your route  [No charge needed  \u00b7  Removing replans the route]  ",
    "actions": [
      "Remove"
    ],
    "live": true,
    "fits": true
  }
};
