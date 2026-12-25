filterByRating :: (Int -> Bool) -> [(String, Int)] -> [String]  
filterByRating p xs = [ a | (a,b) <- xs, p b]

wellRated = filterByRating (>= 90)