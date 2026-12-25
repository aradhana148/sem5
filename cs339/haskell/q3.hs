class Summable c where
    sumC :: Num a => c a -> a

instance Summable [] where
    sumC [] = 0
    sumC (x:xs) = x + sumC xs

instance Summable Maybe where
    sumC Nothing = 0
    sumC (Just x) = x