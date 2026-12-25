data Shape = Circle Double | Rectangle Double Double | Triangle Double Double | Square Double
area :: Shape -> Double
area (Circle r) = pi * r * r
area (Rectangle b h) = b * h
area (Triangle b h) = b * h * 0.5
area (Square s) = area (Rectangle s s)

totalArea :: [Shape] -> Double
totalArea [] = 0 
totalArea (l:ls) = (area l) + totalArea ls
