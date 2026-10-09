namespace Inovance.InoPro.InoControls;

public class ChunkCacheUpdateEventArgs
{
	public int StartLine { get; private set; }

	public int EndLine { get; private set; }

	public ChunkCacheUpdateEventArgs(int startLine, int endLine)
	{
		StartLine = startLine;
		EndLine = endLine;
	}
}
