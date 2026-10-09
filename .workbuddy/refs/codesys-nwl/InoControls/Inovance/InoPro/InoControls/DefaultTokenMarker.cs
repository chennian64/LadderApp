using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class DefaultTokenMarker : ITokenMarker
{
	public string NoWordSep => string.Empty;

	public string WordBreakChars => string.Empty;

	public bool AfterKeyDown(SynEdControl syned, KeyEventArgs e)
	{
		return false;
	}

	public bool AfterUserInput(SynEdControl control, char ch)
	{
		return false;
	}

	public string AutoIndent(SynEdControl control, int nLine)
	{
		return null;
	}

	public bool BeforeUserInput(SynEdControl control, char ch)
	{
		return false;
	}

	public void FindMatchingBracket(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nBracketOffset, out int nBracketLength)
	{
		nBracketOffset = -1;
		nBracketLength = -1;
	}

	public Token FindPreSelectionToken(SynEdControl syned, int nPosition, out int nLineToken)
	{
		nLineToken = 0;
		return null;
	}

	public int GetIndentForLine(SynEdControl control, int nLine)
	{
		return 0;
	}

	public object MarkTokens(object prevContext, object currentContext, ITokenHandler tokenHandler, int nLine, string stLine, Graphics graphics, out bool bNextLineRequested)
	{
		for (int i = 0; i < stLine.Length; i++)
		{
			if (stLine[i] == '\t')
			{
				tokenHandler.HandleToken(Token.TAB, i, 1, graphics, null);
			}
			else if (char.IsWhiteSpace(stLine, i))
			{
				tokenHandler.HandleToken(Token.WHITESPACE, i, 1, graphics, null);
			}
			else
			{
				tokenHandler.HandleToken(10, i, 1, graphics, null);
			}
		}
		tokenHandler.HandleToken(Token.END, stLine.Length, 0, graphics, null);
		bNextLineRequested = false;
		return null;
	}

	public bool OpenIntellisenseOnUserInput(SynEdControl syned)
	{
		return false;
	}

	public bool QueryContinueQuickTip(SynEdControl syned, int position, ref QuickTipData quickTipData, ref int quickTipPosition)
	{
		return false;
	}

	public void QueryStartQuickTip(SynEdControl syned, int position)
	{
	}

	public bool ReplaceIntelliSenseToken(SynEdControl control, Token token)
	{
		return true;
	}

	public void FindMatchingBlocks(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nStartBracketOffset, out int nStartBracketLength, out int nEndBracketOffset, out int nEndBracketLength)
	{
		nStartBracketOffset = -1;
		nStartBracketLength = 0;
		nEndBracketOffset = -1;
		nEndBracketLength = 0;
	}

	public bool ProcessIntelliSenseItem(IntelliSenseItem intelliSenseItem)
	{
		return false;
	}

	public int GetFoldLevel(SynEdControl control, int line)
	{
		return 0;
	}

	public KeywordsPair[] GetFoldKeywords()
	{
		return new KeywordsPair[0];
	}

	public void FindMatchingBlocksWhenSingleDrag(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nStartBlockOffset, out int nStartBlockLength, out int nEndBlockOffset, out int nEndBlockLength)
	{
		nStartBlockOffset = -1;
		nStartBlockLength = -1;
		nEndBlockOffset = -1;
		nEndBlockLength = -1;
	}
}
