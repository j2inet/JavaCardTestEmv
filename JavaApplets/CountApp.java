package net.j2i.example;

import javacard.framework.*;

public class CountApp extends Applet {

    private static final byte INCREMENT_READ = (byte) 0x20;
    private static final byte AUTHOR_READ    = (byte) 0x7E;
    private static final byte[] Greeting = {'H','e','l','l','o',' ','W','o','r','l','d',' '};
    private static final byte[] Author = {'J','o','e','l',' ','I','v','o','r','y',' ','J','o','h','n','s','o','n',',',' ','j','2','i','.','n','e','t'};

    private short currentCount = (short) 0;

    public static void install(byte[] bArray, short bOffset, byte bLength) {
        new CountApp();
    }

    protected CountApp() {
        register();
    }

    /**
     * Writes num as decimal ASCII into buf starting at off.
     * Returns the offset just past the last character written.
     * Works internally with negative values so Short.MIN_VALUE is handled.
     */
    private static short appendShort(short num, byte[] buf, short off) {
        if (num < 0) {
            buf[off++] = (byte) '-';
        } else {
            num = (short) -num;
        }

        // Count digits
        short len = (short) 1;
        for (short t = num; t <= (short) -10; t = (short) (t / 10)) {
            len++;
        }

        short end = (short) (off + len);
        short p = end;
        do {
            buf[--p] = (byte) ('0' - (num % 10));   // num % 10 is <= 0
            num = (short) (num / 10);
        } while (num != 0);

        return end;
    }

    public void process(APDU apdu) {
        if (selectingApplet()) {
            return;
        }

        byte[] buffer = apdu.getBuffer();
        short len;

        switch (buffer[ISO7816.OFFSET_INS]) {
            case INCREMENT_READ:
                // arrayCopyNonAtomic returns destOffset + length
                len = Util.arrayCopyNonAtomic(Greeting, (short) 0, buffer, (short) 0,
                                              (short) Greeting.length);
                len = appendShort(currentCount, buffer, len);
                currentCount++;
                apdu.setOutgoingAndSend((short) 0, len);
                break;

            case AUTHOR_READ:
                len = Util.arrayCopyNonAtomic(Author, (short) 0, buffer, (short) 0,
                                              (short) Author.length);
                apdu.setOutgoingAndSend((short) 0, len);
                break;

            default:
                ISOException.throwIt(ISO7816.SW_INS_NOT_SUPPORTED);
        }
    }
}
