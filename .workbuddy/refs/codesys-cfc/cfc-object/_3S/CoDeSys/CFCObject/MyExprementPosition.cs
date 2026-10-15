using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCObject;

internal class MyExprementPosition : IExprementPosition
{
	public long Position { get; set; }

	public short PositionOffset { get; set; }
}
