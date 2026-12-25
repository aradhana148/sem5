data Food = Burger Int | Pizza Int | Salad

cost :: Food -> Int
cost (Burger a) = a
cost (Pizza a) =a
cost Salad = 50

totalCost :: [Food] -> Int
totalCost a = sum (map cost a)

