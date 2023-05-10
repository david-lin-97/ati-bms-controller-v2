/**
 * Add gobals here
 */
var seconds 	= null;
var wifiConnectInterval = null;

/**
 * Initialize functions here.
 */
$(document).ready(function(){
		
	startCurrentReadingInterval();
 	
});   

/**
 * Gets the measured current readings from the current sensor.
 */
function getCurrentReadings()
{
	$.getJSON('/currentReading',function(data) {
		$("#measured_current_reading").text(data["current_reading"]);
		$("#curren_baseline_low").text(data["baseline_low"]);
		$("#curren_baseline_high").text(data["baseline_high"]);		
	});	
}

function startCurrentReadingInterval()
{
	setInterval(getCurrentReadings, 5000);
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function calibrateCurrentSensor(event)
{
	if(!confirm('Continue calibrating current sensor?')){
		e.preventDefault();
	}
	
	calibration_status = "";
	
    var xhr = new XMLHttpRequest();
    var requestURL = "/calibrateCurrentSensor";
    xhr.open('GET', requestURL, false);
    xhr.send('current_sensor_calibration_status');	

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.current_sensor_calibration_status == 1) 
		{			
    		document.getElementById("calibrate_update_status").innerHTML = "!!! Current sensor calibration successful !!!";			
        } 
        else
		{			
			document.getElementById("calibrate_update_status").style.color = '#FF0000';
            document.getElementById("calibrate_update_status").innerHTML = "!!! Failed to calibrate current sensor !!!";
        }
    }
}


