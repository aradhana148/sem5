import Data.Char
fac :: Int -> Int
fac 0 = 1
fac n = n * fac (n - 1)

type Text = [Char]


mapl = map toLower

f x = x * 2

