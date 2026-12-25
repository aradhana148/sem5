data Color = Red | Green | Blue | Custom Int Int Int

instance Eq Color where
    Red == Red = True
    Blue == Blue = True
    Green == Green = True
    (Custom a b c) == (Custom e f g) = (a==e) && (b==f) && (c==g)
    _ == _ = False