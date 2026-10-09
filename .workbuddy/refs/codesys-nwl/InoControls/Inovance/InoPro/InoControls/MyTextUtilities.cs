using System;

namespace Inovance.InoPro.InoControls;

public abstract class MyTextUtilities
{
	public static void FindMatchingBracket(SynEdControl control, int nLine, int nLineOffset, bool bCancelIfTooSlow, out int nBracketOffset, out int nBracketLength)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		control.Buffer.TokenMarker.FindMatchingBracket(control, nLine, nLineOffset, bCancelIfTooSlow, out nBracketOffset, out nBracketLength);
	}

	public static void FindMatchingBlocks(SynEdControl control, int nLine, int nOffset, bool bCancelIfTooSlow, out int nBracketOffset, out int nBracketLength)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		nBracketOffset = -1;
		nBracketLength = -1;
		if (nOffset >= 0)
		{
			FindMatchingBracket(control, nLine, nOffset, bCancelIfTooSlow, out nBracketOffset, out nBracketLength);
		}
		if (nBracketOffset < 0 && nOffset + 1 < control.Buffer.GetLineLength(nLine))
		{
			FindMatchingBracket(control, nLine, nOffset + 1, bCancelIfTooSlow, out nBracketOffset, out nBracketLength);
		}
	}

	public static void FindMatchingBlocks(SynEdControl control, int nLine, int nOffset, bool bCancelIfTooSlow, out int blockStartOffset, out int blockStartLength, out int blockEndOffset, out int blockEndength, bool isSingleDrag = false)
	{
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		blockStartOffset = -1;
		blockStartLength = 0;
		blockEndOffset = -1;
		blockEndength = 0;
		if (nOffset >= 0)
		{
			if (isSingleDrag)
			{
				control.Buffer.TokenMarker.FindMatchingBlocksWhenSingleDrag(control, nLine, nOffset, bCancelIfTooSlow, out blockStartOffset, out blockStartLength, out blockEndOffset, out blockEndength);
			}
			else
			{
				control.Buffer.TokenMarker.FindMatchingBlocks(control, nLine, nOffset, bCancelIfTooSlow, out blockStartOffset, out blockStartLength, out blockEndOffset, out blockEndength);
			}
		}
	}
}
