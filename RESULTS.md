# Results

Lifetime = generations before the board starts to repeat. Boards are one hex byte per column, bit 0 = top row.

## Longest runs

Five searches on a PC, 414.6 billion random starts in total. Each length was recomputed with a separate
Python simulation.

| Lifetime | Final cycle | Through the hub | Start |
|---|---|---|---|
| 761 | 2 | yes | `ddd64c87493a7e3e0a7c531626` |
| 759 | 1 | no | `df860c882c7e988c288bd9e7f7` |
| 756 | 2 | yes | `c2bb62a536fe55cd05888cf5e0` |
| 746 | 2 | yes | `80a0a8cc15180d45a848b118a0` |
| 732 | 2 | yes | `ecd1e9164a779d3cb9278b9ea7` |

## The hub

Long lifetimes do not get steadily rarer. Of the starts that reach 475 generations, 90% also reach 500, against
44% for the next 25. Most of them have merged into one board, the hub, which lives 475 more generations:

    ......##.#...
    .......#.#...
    ..........#..
    .......#..#..
    ........#...#
    .........####
    ...........#.
    ........#....

In a separate sample, 2105 of the 2494 starts that lived 475 or longer pass through it, up to shifts and flips.
`host/funnel.c` takes such a sample.

## Growing backwards

The predecessor solver (`a53/pred.h`) finds every parent of a board, so a good run can be extended into its past.
On a PC it lost to random starts for equal CPU time: 622 and 605 against 661 and 651. About 98% of random boards
have no parent at all.
