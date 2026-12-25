class Maximal c where
    maxC :: Ord a => a -> c a -> a

instance Maximal [] where 
    maxC d [] = d
    maxC d xs = maximum xs

instance Maximal Maybe where
    maxC d (Nothing) = d
    