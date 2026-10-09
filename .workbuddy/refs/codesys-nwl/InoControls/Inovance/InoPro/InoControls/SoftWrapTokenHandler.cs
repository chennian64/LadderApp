using System.Collections.Generic;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class SoftWrapTokenHandler : DisplayTokenHandler
{
	private bool _bAddedNonWhitespace;

	private bool _bSeenNonWhitespace;

	private Token _end;

	private IList<Chunk> _listToFill;

	private int _nEndOfWhitespace;

	private int _nEndX;

	private int _nInitialSize;

	private int _nWrapMargin;

	public IList<Chunk> ChunkList => _listToFill;

	public override void HandleToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox)
	{
		Chunk chunk = CreateToken(nId, nOffset, nLength, g, inlineTextBox);
		if (chunk == null)
		{
			return;
		}
		AddToken(chunk);
		if (nId == Token.WHITESPACE || nId == Token.TAB)
		{
			if (!_bSeenNonWhitespace)
			{
				_nEndOfWhitespace = _x;
			}
		}
		else
		{
			_bSeenNonWhitespace = true;
		}
		if (_listToFill.Count == _nInitialSize)
		{
			_listToFill.Add(_firstToken);
		}
		else if (nId == Token.WHITESPACE || nId == Token.TAB)
		{
			if (_listToFill.Count != _nInitialSize)
			{
				_end = _lastToken;
				_nEndX = _x;
			}
		}
		else if (_x > _nWrapMargin && _end != null && _bAddedNonWhitespace)
		{
			Chunk chunk2 = new Chunk(_nEndOfWhitespace, _end.Offset + _end.Length)
			{
				Next = _end.Next
			};
			_end.Prev = chunk2;
			_end.Next = null;
			_x += _nEndOfWhitespace - _nEndX;
			_listToFill.Add(chunk2);
			_end = null;
			_nEndX = _x;
		}
		_bAddedNonWhitespace = _bSeenNonWhitespace;
	}

	public void Init(string stText, SyntaxStyle[] styles, ITabExpander expander, IList<Chunk> listToFill, int nWrapMargin)
	{
		Init(stText, styles, expander);
		_nWrapMargin = nWrapMargin;
		_listToFill = listToFill;
		_nInitialSize = listToFill.Count;
		_bSeenNonWhitespace = false;
		_bAddedNonWhitespace = false;
		_nEndX = 0;
		_nEndOfWhitespace = 0;
		_end = null;
	}
}
