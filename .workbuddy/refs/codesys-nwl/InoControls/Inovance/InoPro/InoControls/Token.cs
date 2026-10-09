namespace Inovance.InoPro.InoControls;

public class Token
{
	protected int _nOffset;

	protected int _nLength;

	private byte _nId;

	private Token _next;

	private Token _prev;

	public static readonly byte NULL = 0;

	public static readonly byte WHITESPACE = 253;

	public static readonly byte TAB = 254;

	public static readonly byte END = byte.MaxValue;

	public byte Id
	{
		get
		{
			return _nId;
		}
		internal set
		{
			_nId = value;
		}
	}

	public int Offset => _nOffset;

	public int Length => _nLength;

	public Token Next
	{
		get
		{
			return _next;
		}
		set
		{
			_next = value;
		}
	}

	public Token Prev
	{
		get
		{
			return _prev;
		}
		set
		{
			_prev = value;
		}
	}

	public Token(byte nId, int nOffset, int nLength)
	{
		_nId = nId;
		_nOffset = nOffset;
		_nLength = nLength;
	}
}
