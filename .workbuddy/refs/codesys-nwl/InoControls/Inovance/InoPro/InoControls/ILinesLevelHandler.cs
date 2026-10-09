namespace Inovance.InoPro.InoControls;

public interface ILinesLevelHandler
{
	bool TryAnalysisLineLevel(string docText, out int[] lineLevels);
}
