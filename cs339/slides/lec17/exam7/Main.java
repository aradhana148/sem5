import java.util.List;
import java.util.Arrays;

interface Playable{
    int duration();
}

class Song implements Playable{
    int duration;
    Song(int duration){
        this.duration=duration;
    }
    public int duration(){
        return this.duration;
    }
}

class Playlist implements Playable{
    List<Playable> playlist;
    Playlist(List<Playable> l){
        this.playlist=l;
    }
    public int duration(){
        int sum=0;
        for(Playable i:playlist){
            sum+=i.duration();
        }
        return sum;
    }
}

public class Main{
    public static void main(String[] args){
        Playable song1 = new Song(200);
        Playable song2 = new Song(180);
        Playable playlist = new Playlist(Arrays.asList(song1, song2));
        System.out.println(playlist.duration());
    }
}