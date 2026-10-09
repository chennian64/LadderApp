using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public interface ITokenMarker
{
	string NoWordSep { get; }

	string WordBreakChars { get; }

	bool AfterKeyDown(SynEdControl syned, KeyEventArgs e);

	bool AfterUserInput(SynEdControl control, char ch);

	string AutoIndent(SynEdControl control, int nLine);

	bool BeforeUserInput(SynEdControl control, char ch);

	void FindMatchingBracket(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nBracketOffset, out int nBracketLength);

	void FindMatchingBlocks(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nStartBlockOffset, out int nStartBlockLength, out int nEndBlockOffset, out int nEndBlockLength);

	void FindMatchingBlocksWhenSingleDrag(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nStartBlockOffset, out int nStartBlockLength, out int nEndBlockOffset, out int nEndBlockLength);

	Token FindPreSelectionToken(SynEdControl syned, int nPosition, out int nLineToken);

	int GetIndentForLine(SynEdControl control, int nLine);

	object MarkTokens(object prevContext, object currentContext, ITokenHandler tokenHandler, int nLine, string stLine, Graphics graphics, out bool bNextLineRequested);

	bool OpenIntellisenseOnUserInput(SynEdControl syned);

	bool QueryContinueQuickTip(SynEdControl syned, int position, ref QuickTipData quickTipData, ref int quickTipPosition);

	void QueryStartQuickTip(SynEdControl syned, int position);

	bool ReplaceIntelliSenseToken(SynEdControl control, Token token);

	bool ProcessIntelliSenseItem(IntelliSenseItem intelliSenseItem);

	KeywordsPair[] GetFoldKeywords();
}
