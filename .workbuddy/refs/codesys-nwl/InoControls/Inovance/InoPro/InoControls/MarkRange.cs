using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class MarkRange
{
	private Buffer _buffer;

	private int _nOffset;

	private int _nLength;

	private Brush _brush = Brushes.LightCoral;

	public Buffer Buffer => _buffer;

	public int Offset => _nOffset;

	public int Length => _nLength;

	public Brush Brush
	{
		get
		{
			return _brush;
		}
		set
		{
			_brush = value;
		}
	}

	internal MarkRange(Buffer buffer, int nOffset, int nLength)
	{
		if (buffer == null)
		{
			throw new ArgumentNullException("buffer");
		}
		if (nOffset < 0)
		{
			throw new ArgumentNullException("nOffset");
		}
		if (nLength < 0)
		{
			throw new ArgumentNullException("nLength");
		}
		_buffer = buffer;
		_nOffset = nOffset;
		_nLength = nLength;
	}

	internal void ContentInserted(int nOffset, int nLength)
	{
		if (nOffset < _nOffset)
		{
			_nOffset += nLength;
		}
		else if (nOffset < _nOffset + _nLength)
		{
			_nLength += nLength;
		}
	}

	internal void ContentRemoved(int nOffset, int nLength)
	{
		int nOffset2 = _nOffset;
		int nLength2 = _nLength;
		if (_nOffset >= nOffset)
		{
			nOffset2 -= Math.Min(nLength, _nOffset - nOffset);
			nLength2 += Math.Min(0, _nOffset - nOffset - nLength);
		}
		else
		{
			nOffset2 = _nOffset;
			nLength2 -= Math.Min(nLength, Math.Max(0, _nOffset - nOffset + _nLength));
		}
		nLength2 = Math.Max(0, nLength2);
		_nOffset = nOffset2;
		_nLength = nLength2;
	}
}
