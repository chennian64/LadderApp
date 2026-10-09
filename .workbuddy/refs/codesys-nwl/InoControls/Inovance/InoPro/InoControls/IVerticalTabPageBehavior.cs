namespace Inovance.InoPro.InoControls;

public interface IVerticalTabPageBehavior
{
	string ErrorText { get; }

	event ErrorEventHandler ErrorDetected;

	event ErrorEventHandler ErrorResolved;
}
