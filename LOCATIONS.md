# Finding Keyside locations

Approach the entrance for check-in. At Starlet, look for the public entrance by CR 62. At Sunlite, go up one level. At Snoozing Manatee, stay on the ground floor. A venue with several doors has one check-in point.

The original 12 homes have Keyside listing names and prices. The 13th is Jason's House in Key Lento. Hotel names match local game labels. The exact check-in points in No Vacancy have not been verified.

## Map references

Each reference gives the line in the local build 1.0.2.1 map export, followed by the exterior portal index and, for homes, the interior room index. Lines start at 1. Indices start at 0. Roads are the nearest named roads and may not face the entrance.

| Home ID | Line / portal / room | Nearby road |
| --- | --- | --- |
| rockridge_flat | 1238 / 7 / 5 | NW 10th Ave |
| formosa | 2125 / 9 / 3 | Formosa Ave |
| third_avenue | 1482 / 6 / 2 | SW 3rd Ave |
| perle | 1169 / 1 / 1 | NW 8th Pl |
| seventh_avenue | 1437 / 1 / 3 | SW 7th Ave |
| key_lento | 2452 / 1 / 1 | Peach Palm Dr |
| tallaloko | 2371 / 20 / 7 | Tallaloko Lake Rd |
| grace_avenue | 1952 / 14 / 4 | Grace Ave |
| reservoir | 1932 / 7 / 1 | Reservoir St |
| mamey_circle | 2335 / 22 / 2 | Mamey Cir |
| leaf_links | 822 / 4 / 1 | Delamore Dr |
| ravella | 2180 / 5 / 2 | Ravella Dr |
| star_island | 1529 / 23 / 10 | Sabal Cir |

At **Jason's House**, follow the stairs up to the street-facing door. The default rest point is upstairs. The structure underneath is a separate interior. At **Leaf Links Manor**, the route ends at the street gate. Continue about 74 metres south toward the house to set a bed location. At **Star Island Estate**, use the ground-floor entrance to the main house. The adjacent garage overlaps the house in the map data.

| Rental ID | Line / portal | Nearby road |
| --- | --- | --- |
| starlet | 1681 / 0 | CR 62 |
| easy_inn | 1878 / 0 | I-404 |
| big_day | 1907 / 1 | US-35 |
| grayson | 1609 / 7 | Rockledge Rd |
| sweetbay | 2218 / 2 | South Cunningham Dr |
| plaza_island | 2246 / 1 | Sweetbay Rd |
| manatee | 2013 / 2 | Aminita Rd |
| sunrise | 302 / 0 | Bayside Dr |
| snoozing | 1097 / 6 | Shore Ct |
| sunlite | 981 / 1 | Shore Ct |
| y_hotel | 782 / 11 | Barlow St |
| high_tide | 758 / 3 | Shorebeach Rd |

## How to verify or adjust a point

The local source folder is `TOOL-Wardrobe/work/StoreMap115`. In `placements/levels/interiors.jsonl`, average the portal's `corners_world` to recover its centre. All 25 portals connect an indoor room to the exterior. For most homes, `inside` uses the middle of the room's `bbox_world` in X and Y and one metre above its lower Z. The coordinates in `src/catalog.json` are rounded to two decimal places. Keep IDs stable when tuning coordinates.

`geocode.cjs` resolves the nearest named interior. All 12 rental names matched. `addresses.cjs` provides the districts and road names. The original homes use their corresponding points in the local Homestead `listings.tsv` to resolve photos. Key Lento uses the special local photo ID `ffb7abc1` and accepts a personal `key_lento.jpg` or `key_lento.png` override.

Leaf Links is the one exception to routing to a building portal. Its route uses the midpoint of the two street gates in `doors.tsv` for listing `b577b050`. Portal 4 is the central north opening of the mansion. Its room extends below the floor, so the interior reference uses the room centre in X and Y and one metre above the building's base Z.

These checks establish location and approximate height. Door locks, story restrictions, exact reception counters and furniture positions still need in-game checks. Use the interior references for proximity only. They can intersect furniture or walls.
