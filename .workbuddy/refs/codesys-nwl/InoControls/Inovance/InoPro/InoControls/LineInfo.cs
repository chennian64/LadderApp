namespace Inovance.InoPro.InoControls;

internal class LineInfo
{
	private bool _bChunksValid;

	private bool _bFirstSubregion;

	private bool _bLastSubregion;

	private Chunk _chunks;

	private int _nLength;

	private int _nOffset;

	private int _nPhysicalLine;

	private int _nWidth;

	public Chunk Chunks
	{
		get
		{
			return _chunks;
		}
		set
		{
			_chunks = value;
		}
	}

	public bool ChunksValid
	{
		get
		{
			return _bChunksValid;
		}
		set
		{
			_bChunksValid = value;
		}
	}

	public bool FirstSubregion
	{
		get
		{
			return _bFirstSubregion;
		}
		set
		{
			_bFirstSubregion = value;
		}
	}

	public bool LastSubregion
	{
		get
		{
			return _bLastSubregion;
		}
		set
		{
			_bLastSubregion = value;
		}
	}

	public int Length
	{
		get
		{
			return _nLength;
		}
		set
		{
			_nLength = value;
		}
	}

	public int Offset
	{
		get
		{
			return _nOffset;
		}
		set
		{
			_nOffset = value;
		}
	}

	public int PhysicalLine
	{
		get
		{
			return _nPhysicalLine;
		}
		set
		{
			_nPhysicalLine = value;
		}
	}

	public int Width
	{
		get
		{
			return _nWidth;
		}
		set
		{
			_nWidth = value;
		}
	}
}
