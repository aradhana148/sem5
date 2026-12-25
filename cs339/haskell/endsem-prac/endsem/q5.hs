countBoth :: [Int] -> Int -> (Int, Int)
countBoth [x] d 
    | x>d = (0,1)
    | otherwise = (1,0)
countBoth (x:xs) d
    | x>d = (fst a, 1+ snd a) 
    | otherwise = (fst a + 1, snd a) 
    where a=countBoth xs d