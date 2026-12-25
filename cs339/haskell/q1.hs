filterByListens :: (Int -> Bool) -> [(String, Int)] -> [String]
filterByListens p l = [a |  (a,b) <- l,  p b]

popularSongs :: [(String, Int)] -> [String]
popularSongs songs = filterByListens (>=10000) songs

