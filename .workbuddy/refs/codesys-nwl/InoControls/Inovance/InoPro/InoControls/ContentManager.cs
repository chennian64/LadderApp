using System;

namespace Inovance.InoPro.InoControls;

internal class ContentManager
{
	private int _nGapEnd;

	private int _nGapStart;

	private int _nLength;

	private char[] _text = new char[1024];

	public int Length => _nLength;

	private void EnsureCapacity(int nCapacity)
	{
		if (nCapacity >= _text.Length)
		{
			char[] array = new char[2 * nCapacity];
			Array.Copy(_text, 0, array, 0, _nLength + _nGapEnd - _nGapStart);
			_text = array;
		}
	}

	public string GetText(int nStart, int nLength)
	{
		if (nStart >= _nGapStart)
		{
			return new string(_text, nStart + _nGapEnd - _nGapStart, nLength);
		}
		if (nStart + nLength <= _nGapStart)
		{
			return new string(_text, nStart, nLength);
		}
		return new string(_text, nStart, _nGapStart - nStart) + new string(_text, _nGapEnd, nStart + nLength - _nGapStart);
	}

	public void Insert(int nStart, string stText)
	{
		int length = stText.Length;
		MoveGapStart(nStart);
		if (_nGapEnd - _nGapStart < length)
		{
			EnsureCapacity(_nLength + length + 1024);
			MoveGapEnd(nStart + length + 1024);
		}
		stText.CopyTo(0, _text, nStart, length);
		_nGapStart += length;
		_nLength += length;
	}

	private void MoveGapEnd(int nNewEnd)
	{
		Array.Copy(_text, _nGapEnd, _text, nNewEnd, _nLength - _nGapStart);
		_nGapEnd = nNewEnd;
	}

	private void MoveGapStart(int nNewStart)
	{
		int num = nNewStart + _nGapEnd - _nGapStart;
		if (nNewStart > _nGapStart)
		{
			Array.Copy(_text, _nGapEnd, _text, _nGapStart, nNewStart - _nGapStart);
		}
		else if (nNewStart < _nGapStart)
		{
			Array.Copy(_text, nNewStart, _text, num, _nGapStart - nNewStart);
		}
		_nGapStart = nNewStart;
		_nGapEnd = num;
	}

	public void Remove(int nStart, int nLength)
	{
		MoveGapStart(nStart);
		_nGapEnd += nLength;
		_nLength -= nLength;
	}
}
