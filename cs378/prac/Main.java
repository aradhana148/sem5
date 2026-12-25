import java.util.List;
import java.util.ArrayList;

interface Schedulable{
    int durationMinutes();
}

class Workshop implements Schedulable{
    int baseMinutes;
    Workshop(int t){
        this.baseMinutes=t;
    }
    public int durationMinutes(){
        return this.baseMinutes;
    }
}

class Competition implements Schedulable{
    int rounds;
    int minutesPerRound;
    Competition(int r,int mpr){
        this.rounds=r;
        this.minutesPerRound=mpr;
    }
    public int durationMinutes(){
        return rounds * minutesPerRound;
    }
}

class WorkshopWithQA extends Workshop{
    int qaMinutes;
    WorkshopWithQA(int baseMinutes,int qaMinutes){
        super(baseMinutes);
        this.qaMinutes=qaMinutes;
    }
    public int durationMinutes(){
        return super.durationMinutes()+qaMinutes;
    }
}

public class Main{
    public static int totalDuration(Schedulable[] events){
        int total=0;
        for(Schedulable i:events){
            total+=i.durationMinutes();
        }
        return total;
    }
    public static void main(String[] args) {
        Workshop w=new Workshop(50);
        Competition c=new Competition(3,20);
        WorkshopWithQA wqa=new WorkshopWithQA(45,15);
        Schedulable[] events={w,c,wqa};
        System.out.println(totalDuration(events));

    }
}