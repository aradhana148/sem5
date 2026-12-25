pair :: [Int] -> [Int]
pair [] = []
pair [x] = [x]
pair (x:y:xs) = [(x+y)] ++ pair xs