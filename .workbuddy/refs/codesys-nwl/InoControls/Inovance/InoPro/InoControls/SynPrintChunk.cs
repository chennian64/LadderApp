using System;

namespace Inovance.InoPro.InoControls;

public class SynPrintChunk
{
	public readonly string Text;

	public readonly byte Id;

	public readonly int Line;

	public SynPrintChunk(string stText, byte id, int nLine)
	{
		if (stText == null)
		{
			throw new ArgumentNullException("stText");
		}
		Text = stText;
		Id = id;
		Line = nLine;
	}
}
