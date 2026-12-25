import Data.List
type Candidate = String
type Constituency = String
type Vote = (Candidate, Constituency)

votes :: [Vote]
votes = [ ("P1","North"), ("P2","East"), ("P1","North"), ("P3","West"), ("P2","East"), ("P2","West") ]

constituencies :: [Vote] -> [Constituency]
constituencies a = sort (nub b) where b = map snd a

countInConstituency :: Candidate -> Constituency -> [Vote] -> Int
countInConstituency a b vv = sum [ 1 | x<-vv, x == (a,b)]

performance :: [Vote] -> [(Candidate, [(Constituency,Int)])]
performance v = [ (pi, li) | pi <- pl, let li = [(ci,ni) | ci<-conss, let ni = countInConstituency pi ci v]]
    where 
        pl= sort (nub (map fst v))
        conss = constituencies v

winner :: [Vote] -> Constituency -> Candidate
winner v cons =
 [(pi,ni) | (pi, xs)<-p, (c, ni) <- xs, c == ci]
    where p =performance v

winners :: [Vote] -> [(Constituency, Candidate)]
winners v = [(ci,wi) | ci<-conss, let wi = winner ci]
    where conss = constituencies v