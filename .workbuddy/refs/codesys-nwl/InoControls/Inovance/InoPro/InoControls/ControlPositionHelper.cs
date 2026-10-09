namespace Inovance.InoPro.InoControls;

public abstract class ControlPositionHelper
{
	private static ulong s_OFFSETMASK = 18446744069414584320uL;

	private static ulong s_POSITIONMASK = 4294967295uL;

	public static long CombinePosition(int nOffset, int nLength)
	{
		return ((long)nOffset << 32) + nLength;
	}

	public static void SplitPosition(long nPosition, out int nOffset, out int nLength)
	{
		nOffset = (int)(((ulong)nPosition & s_OFFSETMASK) >> 32);
		nLength = (int)(nPosition & (long)s_POSITIONMASK);
	}
}
